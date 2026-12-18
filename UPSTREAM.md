# Where the upstream code comes from (imported 9 Dec 2026, unmodified in the first commit)

All from B. Parisse's Casio page, https://www-fourier.univ-grenoble-alpes.fr/~parisse/casio/

| Dir | From | What |
|---|---|---|
| `khicas/` | `mpnew.tgz` (2026-12-02) | KhiCAS = giac (CAS, GPL-3.0-or-later headers) + the calculator interface (Eigenmath/Prizm GUI by Gabriel Maia, adapted by Parisse; his docs: "KhiCAS license GPL2"), libbf (Bellard, MIT), qrcodegen (Nayuki, MIT), miniz (MIT), tinymt32 (BSD-3, `tinymt32_license.h`), quickjs (Bellard, MIT, not built). Object files, `.a`, editor backups and built binaries left out. |
| `ustl/` | `ustl.tar.gz` (uSTL 2.1 with Parisse's changes; headers identical to `tommath_ustl.tgz` 2025-04-17) | the small STL giac uses (MIT, `ustl/LICENSE`) |
| `tommath/` | `tommath.tgz` (libtommath 0.39; header identical to `tommath_ustl.tgz`) | bignums (public domain, `tommath/LICENSE`) |

Credits: KhiCAS and giac (c) Bernard Parisse, Institut Fourier, Université Grenoble Alpes;
Eigenmath for Prizm interface by Gabriel Maia (gbl08ma); uSTL by Mike Sharov; LibTomMath by Tom St Denis;
libbf and QuickJS by Fabrice Bellard; QR code generator by Project Nayuki; miniz by Rich Geldreich.
GPL texts: `LICENSE.GPL2`, `LICENSE.GPL3`.
