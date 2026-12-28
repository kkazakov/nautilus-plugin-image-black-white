#include "black-white.h"

#include <errno.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <string.h>

static gboolean
split_extension (const char *path,
                 const char **extension)
{
    if (path == NULL || path[0] == '\0')
        return FALSE;

    const char *basename = strrchr (path, '/');
    basename = basename != NULL ? basename + 1 : path;

    const char *dot = strrchr (basename, '.');
    if (dot == NULL || dot == basename || dot[1] == '\0')
        return FALSE;

    if (extension != NULL)
        *extension = dot + 1;

    return TRUE;
}

static gboolean
format_matches_extension (GdkPixbufFormat *format,
                          const char      *extension)
{
    if (!gdk_pixbuf_format_is_writable (format) ||
        gdk_pixbuf_format_is_disabled (format))
        return FALSE;

    g_auto(GStrv) extensions = gdk_pixbuf_format_get_extensions (format);
    for (guint i = 0; extensions[i] != NULL; i++)
    {
        if (g_ascii_strcasecmp (extensions[i], extension) == 0)
            return TRUE;
    }

    return FALSE;
}

/* The returned format name is the "type" argument for gdk_pixbuf_save(). */
static char *
format_for_path (const char *path)
{
    const char *extension = NULL;
    if (!split_extension (path, &extension))
        return NULL;

    char *format_name = NULL;
    GSList *formats = gdk_pixbuf_get_formats ();

    for (GSList *l = formats; l != NULL && format_name == NULL; l = l->next)
    {
        GdkPixbufFormat *format = l->data;

        if (format_matches_extension (format, extension))
            format_name = gdk_pixbuf_format_get_name (format);
    }

    g_slist_free (formats);
    return format_name;
}

gboolean
black_white_path_is_supported (const char *path)
{
    g_return_val_if_fail (path != NULL, FALSE);

    g_autofree char *format = format_for_path (path);
    return format != NULL;
}

char *
black_white_get_output_path (const char *path)
{
    g_return_val_if_fail (path != NULL, NULL);

    if (!split_extension (path, NULL))
        return NULL;

    const char *basename = strrchr (path, '/');
    basename = basename != NULL ? basename + 1 : path;
    const char *dot = strrchr (basename, '.');

    g_autofree char *directory = g_strndup (path, (gsize) (basename - path));
    g_autofree char *stem = g_strndup (basename, (gsize) (dot - basename));

    return g_strconcat (directory, stem, "-bw.", dot + 1, NULL);
}

static char *
create_temp_file (const char  *output_path,
                  GError     **error)
{
    g_autofree char *directory = g_path_get_dirname (output_path);
    g_autofree char *temp_path = g_strdup_printf ("%s/.image-black-white-XXXXXX", directory);

    int fd = g_mkstemp (temp_path);
    if (fd < 0)
    {
        int saved_errno = errno;
        g_set_error (error,
                     G_IO_ERROR,
                     g_io_error_from_errno (saved_errno),
                     "Could not create temporary file: %s",
                     g_strerror (saved_errno));
        return NULL;
    }

    g_close (fd, NULL);
    return g_steal_pointer (&temp_path);
}

static gboolean
save_grayscale (GdkPixbuf  *pixbuf,
                const char *format,
                const char *path,
                GError    **error)
{
    if (g_strcmp0 (format, "jpeg") == 0)
        return gdk_pixbuf_save (pixbuf, path, format, error,
                                "quality", "92", NULL);

    return gdk_pixbuf_save (pixbuf, path, format, error, NULL);
}

char *
black_white_convert_file (const char  *path,
                          GError     **error)
{
    g_return_val_if_fail (path != NULL, NULL);
    g_return_val_if_fail (error == NULL || *error == NULL, NULL);

    g_autofree char *format = format_for_path (path);
    if (format == NULL)
    {
        g_set_error_literal (error,
                             G_IO_ERROR,
                             G_IO_ERROR_NOT_SUPPORTED,
                             "Unsupported image format");
        return NULL;
    }

    g_autofree char *output_path = black_white_get_output_path (path);
    if (output_path == NULL)
    {
        g_set_error_literal (error,
                             G_IO_ERROR,
                             G_IO_ERROR_NOT_SUPPORTED,
                             "Image filename has no extension");
        return NULL;
    }

    GError *local_error = NULL;
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file (path, &local_error);
    if (pixbuf == NULL)
    {
        g_propagate_prefixed_error (error, local_error, "Could not read image: ");
        return NULL;
    }

    /* Bake EXIF/TIFF orientation into pixels before dropping metadata. */
    GdkPixbuf *oriented = gdk_pixbuf_apply_embedded_orientation (pixbuf);
    if (oriented != NULL)
    {
        g_object_unref (pixbuf);
        pixbuf = oriented;
    }

    if (gdk_pixbuf_get_colorspace (pixbuf) != GDK_COLORSPACE_RGB ||
        gdk_pixbuf_get_bits_per_sample (pixbuf) != 8)
    {
        g_object_unref (pixbuf);
        g_set_error_literal (error,
                             G_IO_ERROR,
                             G_IO_ERROR_NOT_SUPPORTED,
                             "Unsupported image pixel format");
        return NULL;
    }

    /* PNG-compressed ICO entries should be RGBA; opaque RGB breaks some loaders. */
    gboolean output_alpha = gdk_pixbuf_get_has_alpha (pixbuf) ||
                            g_strcmp0 (format, "ico") == 0;
    GdkPixbuf *saturation_source = pixbuf;
    if (output_alpha && !gdk_pixbuf_get_has_alpha (pixbuf))
    {
        saturation_source = gdk_pixbuf_add_alpha (pixbuf, FALSE, 0, 0, 0);
        if (saturation_source == NULL)
        {
            g_object_unref (pixbuf);
            g_set_error_literal (error,
                                 G_IO_ERROR,
                                 G_IO_ERROR_NO_SPACE,
                                 "Could not allocate grayscale image");
            return NULL;
        }
    }

    GdkPixbuf *gray = gdk_pixbuf_new (GDK_COLORSPACE_RGB,
                                      output_alpha,
                                      8,
                                      gdk_pixbuf_get_width (pixbuf),
                                      gdk_pixbuf_get_height (pixbuf));
    if (gray == NULL)
    {
        g_object_unref (saturation_source);
        if (saturation_source != pixbuf)
            g_object_unref (pixbuf);
        g_set_error_literal (error,
                             G_IO_ERROR,
                             G_IO_ERROR_NO_SPACE,
                             "Could not allocate grayscale image");
        return NULL;
    }

    gdk_pixbuf_saturate_and_pixelate (saturation_source, gray, 0.0, FALSE);
    if (saturation_source != pixbuf)
        g_object_unref (saturation_source);
    g_object_unref (pixbuf);

    g_autofree char *temp_path = create_temp_file (output_path, &local_error);
    if (temp_path == NULL)
    {
        g_object_unref (gray);
        g_propagate_error (error, local_error);
        return NULL;
    }

    gboolean saved = save_grayscale (gray, format, temp_path, &local_error);
    g_object_unref (gray);

    if (!saved)
    {
        g_propagate_prefixed_error (error, local_error, "Could not encode image: ");
        g_unlink (temp_path);
        return NULL;
    }

    /* Keep the existing output's mode, otherwise match the source's mode. */
    GStatBuf stat_buf;
    gboolean have_mode = FALSE;
    mode_t mode = 0;

    if (g_stat (output_path, &stat_buf) == 0)
    {
        mode = stat_buf.st_mode & 0777;
        have_mode = TRUE;
    }
    else if (g_stat (path, &stat_buf) == 0)
    {
        mode = stat_buf.st_mode & 0777;
        have_mode = TRUE;
    }

    if (have_mode && g_chmod (temp_path, mode) != 0)
    {
        int saved_errno = errno;
        g_set_error (error,
                     G_IO_ERROR,
                     g_io_error_from_errno (saved_errno),
                     "Could not set output permissions: %s",
                     g_strerror (saved_errno));
        g_unlink (temp_path);
        return NULL;
    }

    if (g_rename (temp_path, output_path) != 0)
    {
        int saved_errno = errno;
        g_set_error (error,
                     G_IO_ERROR,
                     g_io_error_from_errno (saved_errno),
                     "Could not write output file: %s",
                     g_strerror (saved_errno));
        g_unlink (temp_path);
        return NULL;
    }

    return g_steal_pointer (&output_path);
}
