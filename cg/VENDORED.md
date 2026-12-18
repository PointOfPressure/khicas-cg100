Vendored from ~/dev/cg100-addins/lib at f624787 (main, 2026-12-09), unchanged; the CG100+ base library (LGPL-3.0).

FLASH1 (12 Dec 2026): the flash-mode guards of cg100-addins flash1 b5259b9 ported by hand: cg_flash_mode() in cg.h; sys.c and files.c leave the TLB alone in flash mode (shim/fxcg_gint.c too). With a gint without GINT_CU_FLASH cg_flash_mode() is a constant false and the code is as before.
