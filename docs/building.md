# Building it yourself

Players don't need any of this, the repacker in the releases does it all.

This repo is the code that runs inside the game. The game file changes (the
art, Khameleon's model, scripts and sounds) were made with ermaccer's and
Allen's tools and ship as the patch in the releases. They aren't in here.

## What you need

- The [ps2dev](https://github.com/ps2dev/ps2dev) toolchain
  (`build/setup_ps2dev.sh` installs it to `~/ps2dev`, in WSL on Windows)

## Building

```
make            # normal build
make TEST=1     # test build, CPU opponents start every round with almost no health
```

or `build/build_code.sh` from WSL. That gives `endurance.bin`, linked to run
at 0x009C4A00. The exe patch in the releases loads it there as its own
segment and moves the heap up past it.
