/* miniz's inflater (khicas/miniz.c, MIT, Rich Geldreich / RAD Game Tools / Valve), for
   shim/part2.c. Kept outside build/<variant>/k/ so it stays in the mapped image. */
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_ZLIB_APIS
#define MINIZ_LITTLE_ENDIAN 0
#include "../khicas/miniz.c"
