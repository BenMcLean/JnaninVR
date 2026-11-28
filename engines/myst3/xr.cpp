/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/scummsys.h"

#ifdef USE_JNANINVR

#include "engines/myst3/myst3.h"
#include "engines/myst3/cursor.h"
#include "engines/myst3/gfx.h"
#include "engines/myst3/inventory.h"
#include "engines/myst3/movie.h"
#include "engines/myst3/node.h"
#include "engines/myst3/scene.h"
#include "engines/myst3/state.h"

#include "backends/xr/xr.h"

#include "math/glmath.h"
#include "math/matrix4.h"
#include "math/utils.h"

namespace Myst3 {

static float wrap180(float angle) {
	while (angle > 180.0f)
		angle -= 360.0f;
	while (angle < -180.0f)
		angle += 360.0f;
	return angle;
}

static float wrap360(float angle) {
	angle = fmodf(angle, 360.0f);
	return angle < 0.0f ? angle + 360.0f : angle;
}

bool Scene::isXRActive() const {
	return XR::isStereoActive();
}

bool Scene::syncXR() {
	float headYaw, headPitch;
	if (!XR::getHeadOrientation(headYaw, headPitch))
		return false;

	const float current = _vm->_state->getLookAtHeading();
	if (!_xrHaveLast) {
		// Start looking in the direction the game is facing
		_xrYawOffset = current + headYaw;
		_xrHaveLast = true;
	} else {
		// The game turned the view by itself, turn the world with it
		const float change = wrap180(current - _xrLastHeading);
		if (fabsf(change) > 0.01f)
			_xrYawOffset += change;
	}
	_xrLastHeading = current;
	_xrYawOffset = wrap180(_xrYawOffset + XR::consumeTurn());
	return true;
}

void Scene::xrAlignWorld(float referenceHeading) {
	_xrLastHeading = referenceHeading;
}

void Scene::xrAlignToGaze() {
	float headYaw, headPitch;
	if (XR::getHeadOrientation(headYaw, headPitch))
		_xrLastHeading = _xrYawOffset - headYaw;
}

void Scene::applyHeadTracking(float &pitch, float &heading) {
	if (!XR::isStereoActive() || !syncXR())
		return;

	float headYaw, headPitch;
	XR::getHeadOrientation(headYaw, headPitch);

	if (!_vm->_state->getCursorLocked()) {
		limitXRView();
		heading = wrap360(_xrYawOffset - headYaw);
		pitch = headPitch;
	}
}

void Scene::limitXRView() {
	_xrPitchOffset = 0.0f;

	float headYaw, headPitch;
	if (!_vm->isXRPlantView() || _vm->_state->getCursorLocked() || !XR::getHeadOrientation(headYaw, headPitch))
		return;

	_xrPitchOffset = CLIP<float>(headPitch, _vm->_state->getMinPitch(), _vm->_state->getMaxPitch()) - headPitch;

	// The allowed headings go from the minimum to the maximum, possibly through north
	const float minHeading = _vm->_state->getMinHeading();
	const float maxHeading = _vm->_state->getMaxHeading();
	const float range = wrap360(maxHeading - minHeading);
	const float position = wrap360(_xrYawOffset - headYaw - minHeading);
	if (position > range) {
		const float nearest = position - range < 360.0f - position ? maxHeading : minHeading;
		_xrYawOffset = wrap180(nearest + headYaw);
	}
}

bool Scene::getXRPointerDirection(float &pitch, float &heading) {
	// There is no pointer inside a plant, the user aims by looking
	float aimYaw, aimPitch;
	if (!XR::isStereoActive() || _vm->isXRPlantView() || !syncXR() || !XR::getAimOrientation(aimYaw, aimPitch))
		return false;

	heading = _xrYawOffset - aimYaw;
	pitch = aimPitch;
	return true;
}

void Myst3Engine::drawXRFrame() {
	const bool panorama = _xrWorldMovie || (_state->getViewType() == kCube && !_xrTheater);

	if (XR::consumeInventoryToggle() && panorama && !_xrWorldMovie && !isXRPlantView() && _scene->syncXR()) {
		float headYaw, headPitch;
		XR::getHeadOrientation(headYaw, headPitch);
		_inventory->toggleXR(headPitch, _scene->getXRYawOffset() - headYaw);
	} else if (!panorama) {
		_inventory->closeXR();
	}

	if (panorama)
		drawStereoPanorama();
	else
		XR::leaveStereo();
}

bool Myst3Engine::isXRPlantView() const {
	// Only the plants of J'nanin and Edanna that can be aimed limit the camera
	return !_xrWorldMovie && _state->getViewType() == kCube && _state->isCameraLimited();
}

void ScriptedMovie::drawXROverlay(const Common::Rect &frame) {
	if (!_enabled || !_force2d || !_texture)
		return;

	// The position of the movie is relative to the game frame
	const Common::Rect screenRect(
			frame.left + _posU * frame.width() / Renderer::kOriginalWidth,
			frame.top + _posV * frame.height() / Renderer::kFrameHeight,
			frame.left + (_posU + _bink.getWidth()) * frame.width() / Renderer::kOriginalWidth,
			frame.top + (_posV + _bink.getHeight()) * frame.height() / Renderer::kFrameHeight);
	const Common::Rect textureRect(_bink.getWidth(), _bink.getHeight());

	_vm->_gfx->drawTexturedRect2D(screenRect, textureRect, _texture, _transparency / 100.0f, _additiveBlending);
}

void Myst3Engine::drawXRPlantOverlay(int eye, int width, int height) {
	// Fixed to the head, as wide as the usual 80 degree field of view of the game
	const float halfWidth = tanf(Math::deg2rad(40.0f));
	const float halfHeight = halfWidth * Renderer::kFrameHeight / Renderer::kOriginalWidth;

	// Size it from the middle of the edges, to match between eyes when displays are angled
	float centerX, centerY, left, right, top, unused;
	if (!XR::projectFromHead(eye, 0.0f, 0.0f, centerX, centerY)
			|| !XR::projectFromHead(eye, -halfWidth, 0.0f, left, unused)
			|| !XR::projectFromHead(eye, halfWidth, 0.0f, right, unused)
			|| !XR::projectFromHead(eye, 0.0f, halfHeight, unused, top))
		return;

	const float imageHalfWidth = (right - left) / 2;
	const float imageHalfHeight = centerY - top;
	const Common::Rect frame(
			(int)((centerX - imageHalfWidth) * width), (int)((centerY - imageHalfHeight) * height),
			(int)((centerX + imageHalfWidth) * width), (int)((centerY + imageHalfHeight) * height));

	_gfx->selectTargetWindow(nullptr, false, false);
	for (int i = _movies.size() - 1; i >= 0; i--)
		_movies[i]->drawXROverlay(frame);

	// Black out what is beyond the game frame
	Common::Rect hole = frame;
	hole.clip(width, height);
	_gfx->drawRect2D(Common::Rect(0, 0, width, hole.top), 255, 0, 0, 0);
	_gfx->drawRect2D(Common::Rect(0, hole.bottom, width, height), 255, 0, 0, 0);
	_gfx->drawRect2D(Common::Rect(0, hole.top, hole.left, hole.bottom), 255, 0, 0, 0);
	_gfx->drawRect2D(Common::Rect(hole.right, hole.top, width, hole.bottom), 255, 0, 0, 0);
}

bool Myst3Engine::shouldSkipTransitionForXR() const {
	return XR::isSessionRunning() && (_xrTransitionFromPanorama || _state->getViewType() == kCube);
}

bool Myst3Engine::beginXRMovie(bool changesNode) {
	if (!XR::isSessionRunning())
		return false;

	if (_state->getViewType() == kCube && _scene->isXRActive()) {
		// Movies starting in a panorama play inside it, where they start
		_xrWorldMovie = true;
		_xrMovieFov = _state->getLookAtFOV();
		_xrKeepBackdrop = changesNode;
		_xrMovieTurn = 0.0f;
	} else {
		// Otherwise show them in the theatre, together with the flat node they come from
		_xrTheater = true;
	}
	return true;
}

float Movie::setWorldPlacement(float fov, bool slide) {
	static const float scale = 50.0f;

	Math::Vector3d direction = _startDirection;
	const uint32 duration = _bink.getEndTime().msecs();
	if (slide && duration)
		direction = XR::tweenDirection(_startDirection, _endDirection, _bink.getTime() / (float)duration);

	Math::Vector3d u;
	u.set(direction.z(), 0.0f, -direction.x());
	u.normalize();

	Math::Vector3d v = Math::Vector3d::crossProduct(direction, u);
	v.normalize();

	const float halfWidth = scale * tanf(fov * M_PI / 360.0f);
	const float halfHeight = halfWidth * _bink.getHeight() / (float)_bink.getWidth();
	const Math::Vector3d origin = direction * scale;

	_pTopLeft = origin + v * halfHeight - u * halfWidth;
	_pBottomLeft = origin - v * halfHeight - u * halfWidth;
	_pBottomRight = origin - v * halfHeight + u * halfWidth;
	_pTopRight = origin + v * halfHeight + u * halfWidth;

	_is3D = true;
	_force2d = false;

	const Math::Vector3d finish = XR::tweenDirection(_startDirection, _endDirection, 1.0f);
	return Math::rad2deg(atan2f(_endDirection.x(), _endDirection.z()) - atan2f(finish.x(), finish.z()));
}

void Myst3Engine::endXRMovie() {
	if (_state->getViewType() == kCube) {
		// Keep the end of a panorama movie where its video finished.
		// After the theatre, put it where the user is looking.
		if (_xrWorldMovie)
			_scene->xrAlignWorld(_state->getLookAtHeading() - _xrMovieTurn);
		else
			_scene->xrAlignToGaze();
	}

	delete _xrBackdrop;
	_xrBackdrop = nullptr;
	_xrKeepBackdrop = false;
	_xrWorldMovie = false;
	_xrTheater = false;
}

void Myst3Engine::drawStereoPanorama() {
	if (!_gfx->supportsXR())
		return;

	int width, height;
	if (!XR::beginStereo(width, height))
		return;

	_scene->syncXR();
	_scene->limitXRView();
	const float yawOffset = _scene->getXRYawOffset();
	const float pitchOffset = _scene->getXRPitchOffset();

	static const float nearClip = 1.0f;
	static const float farClip = 10000.0f;

	float pointerPitch, pointerHeading;
	const bool hasPointer = _scene->getXRPointerDirection(pointerPitch, pointerHeading);

	_gfx->setXRTarget(width, height);
	for (int eye = 0; eye < 2; eye++) {
		const XR::EyeView &view = XR::getEyeView(eye);

		XR::bindEye(eye);

		const float heading = yawOffset - view.yaw;
		Math::Matrix4 projection = Math::makeFrustumMatrix(
				view.tanLeft * nearClip, view.tanRight * nearClip,
				view.tanDown * nearClip, view.tanUp * nearClip,
				nearClip, farClip);
		Math::Matrix4 modelView(180.0f - heading, view.pitch + pitchOffset, view.roll, Math::EO_YXZ);
		_gfx->setupCameraXR(projection, modelView);

		// While a movie plays inside the panorama, everything around it is black
		if (!_xrWorldMovie && _state->getViewType() == kCube && _node)
			_gfx->renderDrawable(_node, _scene);

		if (!_xrBackdrop) {
			for (int i = _movies.size() - 1; i >= 0; i--)
				_gfx->renderDrawable(_movies[i], _scene);
		}

		for (uint i = 0; i < _drawables.size(); i++) {
			if (_drawables[i]->is3D())
				_gfx->renderDrawable(_drawables[i], _scene);
		}

		if (isXRPlantView())
			drawXRPlantOverlay(eye, width, height);

		_inventory->drawXR();

		float pointerX, pointerY;
		if (hasPointer && _cursor->isVisible() && XR::projectAim(eye, pointerX, pointerY)) {
			const int x = (int)(pointerX * width);
			const int y = (int)(pointerY * height);

			// About three degrees across
			_gfx->selectTargetWindow(nullptr, false, false);
			_cursor->drawAt(Common::Point(x, y), width / 1000.0f);
		}

		XR::endEye(eye);
	}
	_gfx->setXRTarget(0, 0);
	XR::endStereo();

	// Restore the regular camera, used for the desktop window
	_gfx->setupCameraPerspective(_state->getLookAtPitch(), _state->getLookAtHeading(), _state->getLookAtFOV());
}

} // End of namespace Myst3

#endif // USE_JNANINVR
