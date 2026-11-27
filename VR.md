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

- **Flat window only:** VR is enabled by the `SCUMMVM_XR` environment variable,
  which `vr.sh` sets. Running `build-xr/scummvm` by hand does not.
- **Configure options or dependencies changed:** delete `build-xr/` and run
  `./vr.sh` again.
