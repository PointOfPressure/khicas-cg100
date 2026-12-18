# khicas-cg100

giac's computer algebra core as built into CG100+ for the CASIO fx-CG100 (the build that 15 MB calculators get from
[Casio Unlocked](https://casio-unlocked.pages.dev/)). This is the source of the giac part of
[CG100+](https://github.com/PointOfPressure/cg100-plus).

KhiCAS and giac are by Bernard Parisse (Institut Fourier, Université Grenoble Alpes). Where each part comes from and
its licence: `UPSTREAM.md`. giac is GPL-3.0-or-later (`LICENSE.GPL3`).

## Build

1. A toolchain with gint-cu (branch `v1giac`, https://github.com/PointOfPressure/gint-cu): build the toolchain with
   [cgdoom-cg100](https://github.com/cheparukhin/cgdoom-cg100)'s `tools/build-toolchain.sh`, then install gint-cu into it
   with `./cu-build.sh <prefix>` from a gint-cu checkout.
2. With the toolchain at `./toolchain` (a symlink to the prefix is fine), `make VARIANT=light core` gives `build/light/giaccore/` (libgiaccore.a, libustl.a, libtommath.a,
   libsupc++.a, giac_cg.h).
3. In CG100+, `CG_GIAC=<this checkout>/build/light/giaccore CG_TOOLCHAIN=<prefix> tools/build-giac.sh` gives
   `cgos/CGOS-giac.g3a`.

| Dir | What |
|---|---|
| `khicas/` | KhiCAS / giac sources (upstream, see `UPSTREAM.md`) |
| `ustl/`, `tommath/` | uSTL and libtommath, as giac uses them |
| `giaccore/` | the glue that builds giac as a library for CG100+ (`make core`) |
| `cg/`, `shim/` | the CG100+ base and the libfxcg shim, for the standalone KhiCAS build (`make`) |
