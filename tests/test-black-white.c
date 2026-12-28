#include "black-white.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <unistd.h>

static char *
make_temp_dir (void)
{
    GError *error = NULL;
    char *dir = g_dir_make_tmp ("image-black-white-test-XXXXXX", &error);
    g_assert_no_error (error);
    return dir;
}

static void
remove_temp_dir (const char *dir)
{
    GDir *handle = g_dir_open (dir, 0, NULL);
    if (handle != NULL)
    {
        const char *name;
        while ((name = g_dir_read_name (handle)) != NULL)
        {
            g_autofree char *path = g_build_filename (dir, name, NULL);
            g_unlink (path);
        }
        g_dir_close (handle);
    }
    g_rmdir (dir);
}

static guint
count_dir_entries (const char *dir)
{
    GDir *handle = g_dir_open (dir, 0, NULL);
    g_assert_nonnull (handle);

    guint count = 0;
    while (g_dir_read_name (handle) != NULL)
        count++;

    g_dir_close (handle);
    return count;
}

static void
write_bytes (const char  *path,
             const void  *data,
             gsize        length)
{
    GError *error = NULL;
    g_file_set_contents (path, data, (gssize) length, &error);
    g_assert_no_error (error);
}

static GdkPixbuf *
make_test_pixbuf (gboolean with_alpha,
                  gboolean varied_alpha)
{
    static const guint8 colors[16][3] = {
        {255, 0, 0},   {0, 255, 0},   {0, 0, 255},   {255, 255, 0},
        {255, 0, 255}, {0, 255, 255}, {255, 255, 255}, {0, 0, 0},
        {128, 128, 128}, {200, 50, 25}, {25, 200, 50}, {50, 25, 200},
        {10, 20, 30},  {240, 200, 160}, {90, 140, 60}, {33, 66, 99},
    };

    GdkPixbuf *pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, with_alpha, 8, 4, 4);
    g_assert_nonnull (pixbuf);

    int stride = gdk_pixbuf_get_rowstride (pixbuf);
    guchar *pixels = gdk_pixbuf_get_pixels (pixbuf);
    int channels = gdk_pixbuf_get_n_channels (pixbuf);

    for (int y = 0; y < 4; y++)
    {
        for (int x = 0; x < 4; x++)
        {
            int index = y * 4 + x;
            guchar *pixel = pixels + y * stride + x * channels;
            pixel[0] = colors[index][0];
            pixel[1] = colors[index][1];
            pixel[2] = colors[index][2];
            if (with_alpha)
                pixel[3] = varied_alpha ? (guchar) (index * 17) : 255;
        }
    }

    return pixbuf;
}

static gboolean
save_fixture (GdkPixbuf  *pixbuf,
              const char *path,
              const char *format)
{
    GError *error = NULL;
    gboolean saved;

    if (g_strcmp0 (format, "jpeg") == 0)
        saved = gdk_pixbuf_save (pixbuf, path, format, &error,
                                 "quality", "95", NULL);
    else
        saved = gdk_pixbuf_save (pixbuf, path, format, &error, NULL);

    if (!saved)
        g_test_message ("could not create %s fixture: %s", format, error->message);

    g_clear_error (&error);
    return saved;
}

static GdkPixbuf *
reference_grayscale (GdkPixbuf *source)
{
    GdkPixbuf *gray = gdk_pixbuf_new (GDK_COLORSPACE_RGB,
                                      gdk_pixbuf_get_has_alpha (source),
                                      8,
                                      gdk_pixbuf_get_width (source),
                                      gdk_pixbuf_get_height (source));
    g_assert_nonnull (gray);
    gdk_pixbuf_saturate_and_pixelate (source, gray, 0.0, FALSE);
    return gray;
}

static guint
max_channel_difference (GdkPixbuf *a,
                        GdkPixbuf *b,
                        gboolean   compare_alpha)
{
    g_assert_cmpint (gdk_pixbuf_get_width (a), ==, gdk_pixbuf_get_width (b));
    g_assert_cmpint (gdk_pixbuf_get_height (a), ==, gdk_pixbuf_get_height (b));
    if (compare_alpha)
    {
        g_assert_true (gdk_pixbuf_get_has_alpha (a));
        g_assert_true (gdk_pixbuf_get_has_alpha (b));
    }

    int width = gdk_pixbuf_get_width (a);
    int height = gdk_pixbuf_get_height (a);
    int channels_a = gdk_pixbuf_get_n_channels (a);
    int channels_b = gdk_pixbuf_get_n_channels (b);
    int stride_a = gdk_pixbuf_get_rowstride (a);
    int stride_b = gdk_pixbuf_get_rowstride (b);
    const guchar *pixels_a = gdk_pixbuf_get_pixels (a);
    const guchar *pixels_b = gdk_pixbuf_get_pixels (b);
    guint max_difference = 0;

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            const guchar *pa = pixels_a + y * stride_a + x * channels_a;
            const guchar *pb = pixels_b + y * stride_b + x * channels_b;
            int limit = compare_alpha ? 4 : 3;

            for (int c = 0; c < limit; c++)
            {
                guint difference = (guint) ABS ((int) pa[c] - (int) pb[c]);
                if (difference > max_difference)
                    max_difference = difference;
            }
        }
    }

    return max_difference;
}

static guint
grayscale_channel_spread (GdkPixbuf *pixbuf)
{
    int width = gdk_pixbuf_get_width (pixbuf);
    int height = gdk_pixbuf_get_height (pixbuf);
    int channels = gdk_pixbuf_get_n_channels (pixbuf);
    int stride = gdk_pixbuf_get_rowstride (pixbuf);
    const guchar *pixels = gdk_pixbuf_get_pixels (pixbuf);
    guint max_spread = 0;

    for (int y = 0; y < height; y++)
    {
        for (int x = 0; x < width; x++)
        {
            const guchar *pixel = pixels + y * stride + x * channels;
            guint spread = (guint) MAX (ABS ((int) pixel[0] - (int) pixel[1]),
                                        ABS ((int) pixel[1] - (int) pixel[2]));
            if (spread > max_spread)
                max_spread = spread;
        }
    }

    return max_spread;
}

static guchar
pixel_red (GdkPixbuf *pixbuf,
           int        x,
           int        y)
{
    int channels = gdk_pixbuf_get_n_channels (pixbuf);
    return gdk_pixbuf_get_pixels (pixbuf)[y * gdk_pixbuf_get_rowstride (pixbuf) + x * channels];
}

static GdkPixbuf *
load_pixbuf (const char *path)
{
    GError *error = NULL;
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file (path, &error);
    if (pixbuf == NULL)
        g_test_message ("could not load %s: %s", path, error->message);
    g_assert_no_error (error);
    g_assert_nonnull (pixbuf);
    return pixbuf;
}

static void
test_output_paths (void)
{
    static const struct
    {
        const char *input;
        const char *expected;
    } cases[] = {
        {"photo.jpg", "photo-bw.jpg"},
        {"/a/b/photo.JPG", "/a/b/photo-bw.JPG"},
        {"a.b.c.png", "a.b.c-bw.png"},
        {".hidden.webp", ".hidden-bw.webp"},
        {"/dir/.hidden.webp", "/dir/.hidden-bw.webp"},
        {"café 猫.tiff", "café 猫-bw.tiff"},
        {"photo-bw.jpg", "photo-bw-bw.jpg"},
        {"trailing space .bmp", "trailing space -bw.bmp"},
    };

    for (guint i = 0; i < G_N_ELEMENTS (cases); i++)
    {
        g_autofree char *output = black_white_get_output_path (cases[i].input);
        g_assert_cmpstr (output, ==, cases[i].expected);
    }

    static const char *invalid[] = {
        "", "photo", "photo.", ".hidden", "/dir/.hidden", "/", "dir/.",
    };
    for (guint i = 0; i < G_N_ELEMENTS (invalid); i++)
    {
        g_autofree char *output = black_white_get_output_path (invalid[i]);
        g_assert_null (output);
        g_assert_false (black_white_path_is_supported (invalid[i]));
    }

    g_assert_true (black_white_path_is_supported ("photo.jpg"));
    g_assert_true (black_white_path_is_supported ("/a/photo.PNG"));
    g_assert_false (black_white_path_is_supported ("photo.gif"));
    g_assert_false (black_white_path_is_supported ("photo.svg"));
    g_assert_false (black_white_path_is_supported ("photo.heic"));
    g_assert_false (black_white_path_is_supported ("photo.jxl"));
    g_assert_false (black_white_path_is_supported ("photo.txt"));
}

static void
test_formats (void)
{
    static const struct
    {
        const char *filename;
        const char *format;
        gboolean lossy;
    } formats[] = {
        {"image.png", "png", FALSE},
        {"image.jpg", "jpeg", TRUE},
        {"image.jpeg", "jpeg", TRUE},
        {"image.webp", "webp", TRUE},
        {"image.bmp", "bmp", FALSE},
        {"image.tiff", "tiff", FALSE},
        {"image.ico", "ico", FALSE},
        {"image.avif", "avif", TRUE},
    };

    for (guint i = 0; i < G_N_ELEMENTS (formats); i++)
    {
        if (!black_white_path_is_supported (formats[i].filename))
        {
            g_test_message ("skipping unavailable format %s", formats[i].format);
            continue;
        }

        g_autofree char *dir = make_temp_dir ();
        g_autofree char *source_path = g_build_filename (dir, formats[i].filename, NULL);
        g_autofree char *expected_output = black_white_get_output_path (source_path);

        /* Glycin's ICO loader requires RGBA, so keep alpha on all fixtures. */
        GdkPixbuf *fixture = make_test_pixbuf (TRUE, FALSE);
        g_assert_true (save_fixture (fixture, source_path, formats[i].format));
        g_object_unref (fixture);

        g_autofree char *before = NULL;
        gsize before_length = 0;
        g_assert_true (g_file_get_contents (source_path, &before, &before_length, NULL));

        g_autoptr(GdkPixbuf) loaded = load_pixbuf (source_path);
        g_autoptr(GdkPixbuf) expected = reference_grayscale (loaded);

        GError *error = NULL;
        g_autofree char *output_path = black_white_convert_file (source_path, &error);
        g_assert_no_error (error);
        g_assert_cmpstr (output_path, ==, expected_output);
        g_assert_true (g_file_test (output_path, G_FILE_TEST_IS_REGULAR));

        g_autoptr(GdkPixbuf) result = load_pixbuf (output_path);
        guint tolerance = formats[i].lossy ? 24 : 1;
        guint difference = max_channel_difference (expected, result, FALSE);
        g_assert_cmpuint (difference, <=, tolerance);
        g_assert_cmpuint (grayscale_channel_spread (result), <=, formats[i].lossy ? 4 : tolerance);

        g_autofree char *after = NULL;
        gsize after_length = 0;
        g_assert_true (g_file_get_contents (source_path, &after, &after_length, NULL));
        g_assert_cmpuint (before_length, ==, after_length);
        g_assert_cmpmem (before, before_length, after, after_length);

        g_assert_cmpuint (count_dir_entries (dir), ==, 2);
        remove_temp_dir (dir);
    }
}

static void
test_alpha_preserved (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *source_path = g_build_filename (dir, "alpha.png", NULL);
    g_autofree char *expected_output = g_build_filename (dir, "alpha-bw.png", NULL);

    GdkPixbuf *fixture = make_test_pixbuf (TRUE, TRUE);
    g_assert_true (save_fixture (fixture, source_path, "png"));
    g_object_unref (fixture);

    g_autoptr(GdkPixbuf) loaded = load_pixbuf (source_path);
    g_autoptr(GdkPixbuf) expected = reference_grayscale (loaded);

    GError *error = NULL;
    g_autofree char *output_path = black_white_convert_file (source_path, &error);
    g_assert_no_error (error);
    g_assert_cmpstr (output_path, ==, expected_output);

    g_autoptr(GdkPixbuf) result = load_pixbuf (output_path);
    g_assert_true (gdk_pixbuf_get_has_alpha (result));
    g_assert_cmpuint (max_channel_difference (expected, result, TRUE), ==, 0);

    remove_temp_dir (dir);
}

static void
test_unicode_filename (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *source_path = g_build_filename (dir, "café 猫.png", NULL);
    g_autofree char *expected_output = g_build_filename (dir, "café 猫-bw.png", NULL);

    GdkPixbuf *fixture = make_test_pixbuf (FALSE, FALSE);
    g_assert_true (save_fixture (fixture, source_path, "png"));
    g_object_unref (fixture);

    GError *error = NULL;
    g_autofree char *output_path = black_white_convert_file (source_path, &error);
    g_assert_no_error (error);
    g_assert_cmpstr (output_path, ==, expected_output);
    g_assert_true (g_file_test (output_path, G_FILE_TEST_IS_REGULAR));

    remove_temp_dir (dir);
}

static void
test_atomic_overwrite_and_failures (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *source_path = g_build_filename (dir, "photo.png", NULL);
    g_autofree char *target_path = g_build_filename (dir, "photo-bw.png", NULL);

    GdkPixbuf *fixture = make_test_pixbuf (FALSE, FALSE);
    g_assert_true (save_fixture (fixture, source_path, "png"));
    g_object_unref (fixture);

    write_bytes (target_path, "old-target", 10);

    GError *error = NULL;
    g_autofree char *output_path = black_white_convert_file (source_path, &error);
    g_assert_no_error (error);
    g_assert_cmpstr (output_path, ==, target_path);
    g_assert_cmpuint (count_dir_entries (dir), ==, 2);

    g_autoptr(GdkPixbuf) overwritten = load_pixbuf (target_path);
    g_assert_cmpint (gdk_pixbuf_get_width (overwritten), ==, 4);
    g_assert_cmpuint (grayscale_channel_spread (overwritten), <=, 1);

    /* A corrupt source must not disturb an existing target or leave temp files. */
    static const char corrupt[] = "this is not a png";
    static const char sentinel[] = "keep-this-target";
    write_bytes (source_path, corrupt, sizeof (corrupt) - 1);
    write_bytes (target_path, sentinel, sizeof (sentinel) - 1);
    g_clear_error (&error);

    g_autofree char *failed_output = black_white_convert_file (source_path, &error);
    g_assert_null (failed_output);
    g_assert_nonnull (error);
    g_clear_error (&error);

    g_autofree char *target_contents = NULL;
    gsize target_length = 0;
    g_assert_true (g_file_get_contents (target_path, &target_contents, &target_length, NULL));
    g_assert_cmpmem (target_contents, target_length, sentinel, sizeof (sentinel) - 1);
    g_assert_cmpuint (count_dir_entries (dir), ==, 2);

    /* Missing source. */
    g_autofree char *missing_path = g_build_filename (dir, "missing.png", NULL);
    g_autofree char *missing_output = black_white_convert_file (missing_path, &error);
    g_assert_null (missing_output);
    g_assert_nonnull (error);
    g_clear_error (&error);
    g_assert_cmpuint (count_dir_entries (dir), ==, 2);

    /* Unsupported extension. */
    g_autofree char *gif_path = g_build_filename (dir, "animation.gif", NULL);
    write_bytes (gif_path, "GIF89a", 6);
    g_autofree char *gif_output = black_white_convert_file (gif_path, &error);
    g_assert_null (gif_output);
    g_assert_nonnull (error);
    g_assert_true (g_error_matches (error, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED));
    g_clear_error (&error);
    g_assert_cmpuint (count_dir_entries (dir), ==, 3);

    remove_temp_dir (dir);
}

static void
test_permissions (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *source_path = g_build_filename (dir, "mode.png", NULL);
    g_autofree char *target_path = g_build_filename (dir, "mode-bw.png", NULL);

    GdkPixbuf *fixture = make_test_pixbuf (FALSE, FALSE);
    g_assert_true (save_fixture (fixture, source_path, "png"));
    g_object_unref (fixture);

    g_assert_cmpint (g_chmod (source_path, 0640), ==, 0);

    GError *error = NULL;
    g_autofree char *output_path = black_white_convert_file (source_path, &error);
    g_assert_no_error (error);
    g_assert_cmpstr (output_path, ==, target_path);

    GStatBuf stat_buf;
    g_assert_cmpint (g_stat (target_path, &stat_buf), ==, 0);
    g_assert_cmpuint (stat_buf.st_mode & 0777, ==, 0640);

    /* An existing output keeps its own mode. */
    g_assert_cmpint (g_chmod (source_path, 0600), ==, 0);
    g_assert_cmpint (g_chmod (target_path, 0644), ==, 0);
    g_clear_pointer (&output_path, g_free);
    g_clear_error (&error);

    output_path = black_white_convert_file (source_path, &error);
    g_assert_no_error (error);
    g_assert_cmpint (g_stat (target_path, &stat_buf), ==, 0);
    g_assert_cmpuint (stat_buf.st_mode & 0777, ==, 0644);

    remove_temp_dir (dir);
}

static void
test_readonly_directory (void)
{
    if (geteuid () == 0)
    {
        g_test_message ("root ignores directory permissions; skipping");
        return;
    }

    g_autofree char *dir = make_temp_dir ();
    g_autofree char *source_path = g_build_filename (dir, "locked.png", NULL);
    g_autofree char *target_path = g_build_filename (dir, "locked-bw.png", NULL);

    GdkPixbuf *fixture = make_test_pixbuf (FALSE, FALSE);
    g_assert_true (save_fixture (fixture, source_path, "png"));
    g_object_unref (fixture);

    g_assert_cmpint (g_chmod (dir, 0555), ==, 0);

    GError *error = NULL;
    g_autofree char *output_path = black_white_convert_file (source_path, &error);
    g_assert_null (output_path);
    g_assert_nonnull (error);
    g_clear_error (&error);

    g_assert_cmpint (g_chmod (dir, 0755), ==, 0);
    g_assert_false (g_file_test (target_path, G_FILE_TEST_EXISTS));
    g_assert_cmpuint (count_dir_entries (dir), ==, 1);

    remove_temp_dir (dir);
}

/* Insert a minimal EXIF APP1 segment with only Orientation into a JPEG. */
static void
insert_exif_orientation (const char  *jpeg_path,
                         guint16       orientation)
{
    g_autofree char *jpeg = NULL;
    gsize jpeg_length = 0;
    g_assert_true (g_file_get_contents (jpeg_path, &jpeg, &jpeg_length, NULL));
    g_assert_cmpuint (jpeg_length, >, 2);
    g_assert_cmphex ((guchar) jpeg[0], ==, 0xff);
    g_assert_cmphex ((guchar) jpeg[1], ==, 0xd8);

    const guint8 tiff[] = {
        'I', 'I', 0x2a, 0x00, 0x08, 0x00, 0x00, 0x00,
        0x01, 0x00,
        0x12, 0x01, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00,
        (guint8) (orientation & 0xff), (guint8) (orientation >> 8), 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
    };

    guint16 segment_length = (guint16) (2 + 6 + sizeof (tiff));
    g_autoptr(GByteArray) out = g_byte_array_new ();
    const guint8 soi[] = {0xff, 0xd8};
    const guint8 marker[] = {0xff, 0xe1, (guint8) (segment_length >> 8), (guint8) (segment_length & 0xff)};
    const guint8 exif_header[] = {'E', 'x', 'i', 'f', 0x00, 0x00};

    g_byte_array_append (out, soi, sizeof (soi));
    g_byte_array_append (out, marker, sizeof (marker));
    g_byte_array_append (out, exif_header, sizeof (exif_header));
    g_byte_array_append (out, tiff, sizeof (tiff));
    g_byte_array_append (out, (const guint8 *) jpeg + 2, jpeg_length - 2);

    write_bytes (jpeg_path, out->data, out->len);
}

static void
test_orientation_applied (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *source_path = g_build_filename (dir, "rotated.jpg", NULL);
    g_autofree char *expected_output = g_build_filename (dir, "rotated-bw.jpg", NULL);

    /* 4x2 stored image: red top-left, green top-right, blue bottom-left, white bottom-right. */
    GdkPixbuf *fixture = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8, 4, 2);
    g_assert_nonnull (fixture);
    gdk_pixbuf_fill (fixture, 0x808080ff);
    guchar *pixels = gdk_pixbuf_get_pixels (fixture);
    int stride = gdk_pixbuf_get_rowstride (fixture);
    guchar *p;

    p = pixels + 0 * stride + 0 * 3;
    p[0] = 255; p[1] = 0; p[2] = 0;
    p = pixels + 0 * stride + 3 * 3;
    p[0] = 0; p[1] = 255; p[2] = 0;
    p = pixels + 1 * stride + 0 * 3;
    p[0] = 0; p[1] = 0; p[2] = 255;
    p = pixels + 1 * stride + 3 * 3;
    p[0] = 255; p[1] = 255; p[2] = 255;

    g_assert_true (save_fixture (fixture, source_path, "jpeg"));
    g_object_unref (fixture);

    insert_exif_orientation (source_path, 6);

    g_autoptr(GdkPixbuf) loaded = load_pixbuf (source_path);
    const char *orientation = gdk_pixbuf_get_option (loaded, "orientation");
    g_assert_cmpstr (orientation, ==, "6");

    GError *error = NULL;
    g_autofree char *output_path = black_white_convert_file (source_path, &error);
    g_assert_no_error (error);
    g_assert_cmpstr (output_path, ==, expected_output);

    g_autoptr(GdkPixbuf) result = load_pixbuf (output_path);
    g_assert_cmpint (gdk_pixbuf_get_width (result), ==, 2);
    g_assert_cmpint (gdk_pixbuf_get_height (result), ==, 4);

    /* Rotate 90° CW: old bottom-left becomes top-left, old top-left becomes top-right. */
    g_assert_cmpint (pixel_red (result, 0, 0), <, 55);      /* blue -> dark */
    g_assert_cmpint (pixel_red (result, 1, 0), >, 55);
    g_assert_cmpint (pixel_red (result, 1, 0), <, 100);     /* red -> medium-dark */
    g_assert_cmpint (pixel_red (result, 1, 3), >, 125);
    g_assert_cmpint (pixel_red (result, 1, 3), <, 180);     /* green -> medium-bright */
    g_assert_cmpint (pixel_red (result, 0, 3), >, 230);     /* white -> bright */

    remove_temp_dir (dir);
}

int
main (int    argc,
      char **argv)
{
    g_test_init (&argc, &argv, NULL);

    g_test_add_func ("/black-white/output-paths", test_output_paths);
    g_test_add_func ("/black-white/formats", test_formats);
    g_test_add_func ("/black-white/alpha", test_alpha_preserved);
    g_test_add_func ("/black-white/unicode-filename", test_unicode_filename);
    g_test_add_func ("/black-white/atomic-overwrite-and-failures", test_atomic_overwrite_and_failures);
    g_test_add_func ("/black-white/permissions", test_permissions);
    g_test_add_func ("/black-white/readonly-directory", test_readonly_directory);
    g_test_add_func ("/black-white/orientation", test_orientation_applied);

    return g_test_run ();
}
