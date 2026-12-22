# khicas-cg100

giac's computer algebra core as built into CG100+ for the CASIO fx-CG100 (the build that 15 MB calculators get from
[Casio Unlocked](https://casio-unlocked.pages.dev/)). This is the source of the giac part of
[CG100+](https://github.com/PointOfPressure/cg100-plus).

KhiCAS and giac are by Bernard Parisse (Institut Fourier, Université Grenoble Alpes). Where each part comes from and
its licence: `UPSTREAM.md`. giac is GPL-3.0-or-later (`LICENSE.GPL3`).

## Build

1. The toolchain: `tools/get-toolchain.sh` in a [cg100-plus](https://github.com/PointOfPressure/cg100-plus) checkout gets the
   prebuilt compiler and installs [gint-cu](https://github.com/PointOfPressure/gint-cu) into it (Linux x86_64; its
   docs/DEVELOPING.md says how to build one yourself).
2. With the toolchain at `./toolchain` (a symlink is fine: `ln -s ~/.local/share/cg100-toolchain toolchain`), `make VARIANT=light core` gives `build/light/giaccore/` (libgiaccore.a, libustl.a, libtommath.a,
   libsupc++.a, giac_cg.h).
3. In a cg100-plus checkout next to this one, `tools/build-giac.sh` gives `cgos/CGOS-giac.g3a` (`CG_GIAC` points at
   another `giaccore`).

| Dir | What |
|---|---|
| `khicas/` | KhiCAS / giac sources (upstream, see `UPSTREAM.md`) |
| `ustl/`, `tommath/` | uSTL and libtommath, as giac uses them |
| `giaccore/` | the glue that builds giac as a library for CG100+ (`make core`) |
| `cg/`, `shim/` | the CG100+ base and the libfxcg shim, for the standalone KhiCAS build (`make`) |
