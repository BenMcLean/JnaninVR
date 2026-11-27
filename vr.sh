#!/bin/sh
# Builds and launches the OpenXR build of this fork in build-xr/. See VR.md.
set -e

ROOT="$(cd "$(dirname "$0")" && pwd)"
BUILD="$ROOT/build-xr"
# SteamVR on Linux ARM64 keeps its OpenXR loader outside the library search path
STEAMVR_LIB=/opt/steamvr/bin/linuxarm64

usage() {
	cat <<EOF
Usage:
  ./vr.sh [run] [ScummVM arguments]   build, then launch in VR
  ./vr.sh build                       build only
  ./vr.sh help                        show this text
EOF
}

configure_build() {
	set -- --disable-all-engines --enable-engine=myst3 --enable-openxr --disable-cjk-languages

	if [ -f "$STEAMVR_LIB/libopenxr_loader.so" ]; then
		prefix="$BUILD/openxr-prefix"
		mkdir -p "$prefix/include" "$prefix/lib"
		ln -sfn /usr/include/openxr "$prefix/include/openxr"
		ln -sfn "$STEAMVR_LIB/libopenxr_loader.so" "$prefix/lib/libopenxr_loader.so"
		# -L has to come before /usr/lib, which may hold another libopenxr_loader
		LDFLAGS="$LDFLAGS -L$prefix/lib -Wl,-rpath,$STEAMVR_LIB"
		export LDFLAGS
		set -- "$@" --with-openxr-prefix="$prefix"
	fi

	"$ROOT/configure" "$@"
}

build() {
	mkdir -p "$BUILD"
	cd "$BUILD"

	[ -f config.mk ] || configure_build

	# configure carries on without OpenXR if it cannot find it
	if ! grep -q '^USE_OPENXR = 1' config.mk; then
		echo "OpenXR was not found by configure, see $BUILD/config.log." >&2
		echo "Fix that, delete $BUILD and try again." >&2
		exit 1
	fi

	make -j"$(nproc)"
}

case "$1" in
help | -h | --help)
	usage
	;;
build)
	build
	;;
*)
	[ "$1" != run ] || shift
	build
	# VR is off unless SCUMMVM_XR is set; the Linux OpenXR backend needs X11
	# The GUI data files are not installed, so use the ones in the source tree
	SCUMMVM_XR=1 SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-x11}" exec ./scummvm --themepath="$ROOT/gui/themes" "$@"
	;;
esac
