#pragma once

#include <glib.h>

G_BEGIN_DECLS

/* TRUE when the filename extension maps to a format that GdkPixbuf can save. */
gboolean black_white_path_is_supported (const char *path);

/* Returns "<dirname>/<stem>-bw.<ext>", or NULL when path has no extension. */
char *black_white_get_output_path (const char *path);

/* Writes "<stem>-bw.<ext>" next to path. The original is never modified.
 * Returns the newly allocated output path, or NULL with error set. */
char *black_white_convert_file (const char *path, GError **error);

G_END_DECLS
