# JnaninVR: building and running in VR

On Linux ARM64 (Steam Frame), from the repository root:

    ./vr.sh

This builds into `build-xr/` and launches ScummVM in VR. The first build
configures the tree; later ones only recompile what changed.

| Command                | Effect                                     |
|------------------------|--------------------------------------------|
| `./vr.sh`              | Build, then open the ScummVM launcher      |
| `./vr.sh run myst3-win`| Build, then start that game directly       |
| `./vr.sh run -d1`      | Build and launch with XR debug messages    |
| `./vr.sh build`        | Build only                                 |

The launcher and other menus are shown on a virtual screen in the headset: point
a controller at it and pull the trigger to click. If you look away from the
screen for a moment it moves in front of you, and clicking a thumbstick brings it
there at once. To end up there again after quitting a game, enable "Return to
the launcher when leaving a game" under Global Options, GUI.

## Aimable plants

Inside the Hearken Ferns and other plants you can aim, you aim by looking around,
and pull the trigger to do what a click does in the original game. The view stops
where the plant cannot turn any further.

## Video motion

In Myst III, a video playing inside a panorama can move from where it starts to
where it ends. Set `xr_video_motion` in `scummvm.ini`, under `[scummvm]` or a
game's section, while ScummVM is closed:

| Value    | Effect                                                   |
|----------|----------------------------------------------------------|
| `linear` | Move at a constant speed (default)                       |
| `ease`   | Move, speeding up and slowing down                       |
| `none`   | Stay put; the world turns to meet the video when it ends |

## Getting upstream ScummVM changes

About once a week, and shortly before a release:

    ./sync-upstream.sh

This adds the `upstream` remote if it is missing, merges `upstream/master` into
the current branch and builds it. The merge is left uncommitted: test it, then
run `git commit && git push`, or `git merge --abort` to drop it.

After pushing, run the "VR release" workflow by hand from the Actions tab to
check the Linux and Windows builds without releasing anything. Android is not
covered by it.

## Requirements

- SteamVR, set as the active OpenXR runtime
- ScummVM's usual build dependencies and the OpenXR headers
- A supported game (currently Myst III), added once with "Add Game..."

## Troubleshooting

- **Flat window only:** every VR build, debug or release, starts in VR and falls
  back to the window if that fails; the warnings in the terminal say why. Check
  that `SCUMMVM_XR` is not set to `0`, and on Linux that `SDL_VIDEODRIVER` is
  unset or `x11`.
- **VR not wanted:** set the `SCUMMVM_XR` environment variable to `0`. On
  Android, set `xr=false` in `scummvm.ini`.
- **Configure options or dependencies changed:** delete `build-xr/` and run
  `./vr.sh` again.
