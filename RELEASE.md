# v1 release checklist

Use this checklist before tagging a release.

## Build

```sh
make clean
make install
```

## Smoke test

- Studio One discovers `sobridge` under Effects.
- `LOAD` opens a Windows VST3.
- `TOGGLE` hides and restores the Wine editor window.
- `RESTART` restarts the worker and reloads the selected plug-in.
- Audio passes without glitches at 128 or 256 samples in a light session.
- Latency display updates and total latency equals bridge + plug-in latency.

## State test

- Load a normal Windows VST3 effect.
- Change a visible/audible setting.
- Save the Studio One project.
- Quit Studio One completely.
- Reopen the project.
- Confirm the Windows VST3 path and settings restore.

## Regression baseline

Known-good baseline at time of release:

- memfd fd-inheritance transport
- async 3-slot ring buffer
- separate Wine audio/UI threads
- Studio One bitmap UI
- documented VST3 state restore
- no release logging
- single-command `make install`

## Notes

Keep release builds free of logging/debug work. Add diagnostics only on temporary branches when investigating a specific failure.
