#include <nautilus-extension.h>

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <gmodule.h>
#include <string.h>

#ifndef IMAGE_BLACK_WHITE_MODULE_PATH
#error "IMAGE_BLACK_WHITE_MODULE_PATH must point at the built extension module"
#endif

static GTypeModule *test_module;
static GType provider_type;

/* Minimal GTypeModule so the real extension module can register its type. */

typedef struct
{
    GTypeModule parent_instance;
} TestModule;

typedef struct
{
    GTypeModuleClass parent_class;
} TestModuleClass;

G_DEFINE_TYPE (TestModule, test_module, G_TYPE_TYPE_MODULE)

static gboolean
test_module_load (GTypeModule *module)
{
    return TRUE;
}

static void
test_module_unload (GTypeModule *module)
{
}

static void
test_module_class_init (TestModuleClass *klass)
{
    G_TYPE_MODULE_CLASS (klass)->load = test_module_load;
    G_TYPE_MODULE_CLASS (klass)->unload = test_module_unload;
}

static void
test_module_init (TestModule *self)
{
}

static void
load_extension_module (void)
{
    GModule *handle = g_module_open (IMAGE_BLACK_WHITE_MODULE_PATH,
                                     G_MODULE_BIND_LAZY | G_MODULE_BIND_LOCAL);
    if (handle == NULL)
        g_error ("could not open %s: %s", IMAGE_BLACK_WHITE_MODULE_PATH, g_module_error ());

    gpointer initialize_symbol = NULL;
    gpointer list_types_symbol = NULL;
    if (!g_module_symbol (handle, "nautilus_module_initialize", &initialize_symbol) ||
        !g_module_symbol (handle, "nautilus_module_list_types", &list_types_symbol))
        g_error ("extension module is missing Nautilus entry points: %s", g_module_error ());

    test_module = g_object_new (test_module_get_type (), NULL);
    if (!g_type_module_use (G_TYPE_MODULE (test_module)))
        g_error ("could not load test GTypeModule");

    void (*initialize) (GTypeModule *) = NULL;
    void (*list_types) (const GType **, int *) = NULL;
    memcpy (&initialize, &initialize_symbol, sizeof (initialize));
    memcpy (&list_types, &list_types_symbol, sizeof (list_types));

    initialize (G_TYPE_MODULE (test_module));

    const GType *types = NULL;
    int n_types = 0;
    list_types (&types, &n_types);

    g_assert_cmpint (n_types, ==, 1);
    g_assert_true (types != NULL);
    g_assert_true (types[0] != G_TYPE_INVALID);
    g_assert_true (g_type_is_a (types[0], NAUTILUS_TYPE_MENU_PROVIDER));

    provider_type = types[0];
    (void) handle;
}

/* Mock NautilusFileInfo. */

typedef struct
{
    GObject parent_instance;
    char *path;
    char *uri;
    char *mime_type;
    GFileType file_type;
} MockFileInfo;

typedef struct
{
    GObjectClass parent_class;
} MockFileInfoClass;

static void mock_file_info_file_info_init (NautilusFileInfoInterface *iface);

G_DEFINE_TYPE_WITH_CODE (MockFileInfo, mock_file_info, G_TYPE_OBJECT,
                         G_IMPLEMENT_INTERFACE (NAUTILUS_TYPE_FILE_INFO,
                                                mock_file_info_file_info_init))
G_DEFINE_AUTOPTR_CLEANUP_FUNC (MockFileInfo, g_object_unref)

static gboolean
mock_is_gone (NautilusFileInfo *file_info)
{
    return FALSE;
}

static char *
mock_get_name (NautilusFileInfo *file_info)
{
    MockFileInfo *self = (MockFileInfo *) file_info;
    if (self->uri != NULL)
    {
        g_autoptr(GFile) file = g_file_new_for_uri (self->uri);
        return g_file_get_basename (file);
    }
    g_autofree char *basename = g_path_get_basename (self->path);
    return g_strdup (basename);
}

static char *
mock_get_uri (NautilusFileInfo *file_info)
{
    MockFileInfo *self = (MockFileInfo *) file_info;
    if (self->uri != NULL)
        return g_strdup (self->uri);

    g_autoptr(GFile) file = g_file_new_for_path (self->path);
    return g_file_get_uri (file);
}

static char *
mock_get_mime_type (NautilusFileInfo *file_info)
{
    MockFileInfo *self = (MockFileInfo *) file_info;
    return g_strdup (self->mime_type);
}

static gboolean
mock_is_mime_type (NautilusFileInfo *file_info,
                   const char       *mime_type)
{
    MockFileInfo *self = (MockFileInfo *) file_info;
    return g_strcmp0 (self->mime_type, mime_type) == 0;
}

static gboolean
mock_is_directory (NautilusFileInfo *file_info)
{
    MockFileInfo *self = (MockFileInfo *) file_info;
    return self->file_type == G_FILE_TYPE_DIRECTORY;
}

static GFileType
mock_get_file_type (NautilusFileInfo *file_info)
{
    MockFileInfo *self = (MockFileInfo *) file_info;
    return self->file_type;
}

static GFile *
mock_get_location (NautilusFileInfo *file_info)
{
    MockFileInfo *self = (MockFileInfo *) file_info;
    if (self->uri != NULL)
        return g_file_new_for_uri (self->uri);

    return g_file_new_for_path (self->path);
}

static gboolean
mock_can_write (NautilusFileInfo *file_info)
{
    return TRUE;
}

static void
mock_file_info_file_info_init (NautilusFileInfoInterface *iface)
{
    iface->is_gone = mock_is_gone;
    iface->get_name = mock_get_name;
    iface->get_uri = mock_get_uri;
    iface->get_mime_type = mock_get_mime_type;
    iface->is_mime_type = mock_is_mime_type;
    iface->is_directory = mock_is_directory;
    iface->get_file_type = mock_get_file_type;
    iface->get_location = mock_get_location;
    iface->can_write = mock_can_write;
}

static void
mock_file_info_finalize (GObject *object)
{
    MockFileInfo *self = (MockFileInfo *) object;
    g_clear_pointer (&self->path, g_free);
    g_clear_pointer (&self->uri, g_free);
    g_clear_pointer (&self->mime_type, g_free);

    G_OBJECT_CLASS (mock_file_info_parent_class)->finalize (object);
}

static void
mock_file_info_class_init (MockFileInfoClass *klass)
{
    G_OBJECT_CLASS (klass)->finalize = mock_file_info_finalize;
}

static void
mock_file_info_init (MockFileInfo *self)
{
    self->file_type = G_FILE_TYPE_REGULAR;
}

static MockFileInfo *
mock_file_info_new_local (const char *path,
                          const char *mime_type,
                          GFileType   file_type)
{
    MockFileInfo *self = g_object_new (mock_file_info_get_type (), NULL);
    self->path = g_strdup (path);
    self->mime_type = g_strdup (mime_type);
    self->file_type = file_type;
    return self;
}

static MockFileInfo *
mock_file_info_new_remote (const char *uri,
                           const char *mime_type)
{
    MockFileInfo *self = g_object_new (mock_file_info_get_type (), NULL);
    self->uri = g_strdup (uri);
    self->mime_type = g_strdup (mime_type);
    self->file_type = G_FILE_TYPE_REGULAR;
    return self;
}

/* Helpers. */

static char *
make_temp_dir (void)
{
    GError *error = NULL;
    char *dir = g_dir_make_tmp ("image-black-white-extension-test-XXXXXX", &error);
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
            if (g_file_test (path, G_FILE_TEST_IS_DIR))
                g_rmdir (path);
            else
                g_unlink (path);
        }
        g_dir_close (handle);
    }
    g_rmdir (dir);
}

static void
write_test_image (const char *path)
{
    GdkPixbuf *pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8, 4, 4);
    g_assert_nonnull (pixbuf);
    gdk_pixbuf_fill (pixbuf, 0xff8000ff);

    GError *error = NULL;
    g_assert_true (gdk_pixbuf_save (pixbuf, path, "png", &error, NULL));
    g_assert_no_error (error);
    g_object_unref (pixbuf);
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

static gboolean
file_is_grayscale (const char *path)
{
    GError *error = NULL;
    GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file (path, &error);
    if (pixbuf == NULL)
    {
        g_test_message ("could not load %s: %s", path, error->message);
        g_clear_error (&error);
        return FALSE;
    }

    int width = gdk_pixbuf_get_width (pixbuf);
    int height = gdk_pixbuf_get_height (pixbuf);
    int channels = gdk_pixbuf_get_n_channels (pixbuf);
    int stride = gdk_pixbuf_get_rowstride (pixbuf);
    const guchar *pixels = gdk_pixbuf_get_pixels (pixbuf);
    gboolean grayscale = TRUE;

    for (int y = 0; y < height && grayscale; y++)
    {
        for (int x = 0; x < width; x++)
        {
            const guchar *pixel = pixels + y * stride + x * channels;
            if (ABS ((int) pixel[0] - (int) pixel[1]) > 1 ||
                ABS ((int) pixel[1] - (int) pixel[2]) > 1)
            {
                grayscale = FALSE;
                break;
            }
        }
    }

    g_object_unref (pixbuf);
    return grayscale;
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

static gboolean
wait_for_file (const char *path,
               gint64      timeout_us)
{
    gint64 deadline = g_get_monotonic_time () + timeout_us;

    while (!g_file_test (path, G_FILE_TEST_IS_REGULAR))
    {
        while (g_main_context_iteration (NULL, FALSE))
            ;
        if (g_get_monotonic_time () > deadline)
            return FALSE;
        g_usleep (1000);
    }

    /* Let the GTask completion callback run. */
    gint64 quiet_until = g_get_monotonic_time () + 50000;
    while (g_get_monotonic_time () < quiet_until)
    {
        while (g_main_context_iteration (NULL, FALSE))
            ;
        g_usleep (1000);
    }

    g_assert_cmpuint (g_main_context_pending (NULL), ==, 0);
    return TRUE;
}

static NautilusMenuProvider *
new_provider (void)
{
    return NAUTILUS_MENU_PROVIDER (g_object_new (provider_type, NULL));
}

static GList *
query_menu (NautilusMenuProvider *provider,
            GList                *file_infos)
{
    return nautilus_menu_provider_get_file_items (provider, file_infos);
}

static void
assert_menu_item_identity (GList *items)
{
    g_assert_nonnull (items);
    g_assert_null (items->next);

    NautilusMenuItem *item = items->data;
    g_autofree char *name = NULL;
    g_autofree char *label = NULL;
    g_object_get (item, "name", &name, "label", &label, NULL);

    g_assert_cmpstr (name, ==, "NautilusImageBlackWhite::convert-to-bw");
    g_assert_cmpstr (label, ==, "Convert to B/W");
}

/* Tests. */

static void
test_menu_filtering (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *image_path = g_build_filename (dir, "photo.png", NULL);
    g_autofree char *second_path = g_build_filename (dir, "second.png", NULL);
    g_autofree char *text_path = g_build_filename (dir, "notes.txt", NULL);
    g_autofree char *gif_path = g_build_filename (dir, "animation.gif", NULL);
    g_autofree char *svg_path = g_build_filename (dir, "drawing.svg", NULL);
    g_autofree char *directory_path = g_build_filename (dir, "folder.png", NULL);
    g_autofree char *missing_path = g_build_filename (dir, "missing.png", NULL);

    write_test_image (image_path);
    write_test_image (second_path);
    write_bytes (text_path, "hello", 5);
    write_bytes (gif_path, "GIF89a", 6);
    write_bytes (svg_path, "<svg/>", 6);
    g_assert_cmpint (g_mkdir (directory_path, 0755), ==, 0);

    g_autoptr(NautilusMenuProvider) provider = new_provider ();

    /* Valid local image. */
    {
        g_autoptr(MockFileInfo) info = mock_file_info_new_local (image_path, "image/png", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, info);
        GList *items = query_menu (provider, files);
        g_list_free (files);
        assert_menu_item_identity (items);
        nautilus_menu_item_list_free (items);
    }

    /* Multiple valid images still yield one action. */
    {
        g_autoptr(MockFileInfo) first = mock_file_info_new_local (image_path, "image/png", G_FILE_TYPE_REGULAR);
        g_autoptr(MockFileInfo) second = mock_file_info_new_local (second_path, "image/png", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, first);
        files = g_list_append (files, second);
        GList *items = query_menu (provider, files);
        g_list_free (files);
        assert_menu_item_identity (items);
        nautilus_menu_item_list_free (items);
    }

    /* Empty selection. */
    g_assert_null (query_menu (provider, NULL));

    /* Non-image MIME. */
    {
        g_autoptr(MockFileInfo) info = mock_file_info_new_local (text_path, "text/plain", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, info);
        g_assert_null (query_menu (provider, files));
        g_list_free (files);
    }

    /* Image MIME, but not a writable GdkPixbuf format. */
    {
        g_autoptr(MockFileInfo) gif = mock_file_info_new_local (gif_path, "image/gif", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, gif);
        g_assert_null (query_menu (provider, files));
        g_list_free (files);

        g_autoptr(MockFileInfo) svg = mock_file_info_new_local (svg_path, "image/svg+xml", G_FILE_TYPE_REGULAR);
        files = g_list_append (NULL, svg);
        g_assert_null (query_menu (provider, files));
        g_list_free (files);
    }

    /* Supported extension, but Nautilus does not consider it an image. */
    {
        g_autoptr(MockFileInfo) info = mock_file_info_new_local (image_path, "application/octet-stream", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, info);
        g_assert_null (query_menu (provider, files));
        g_list_free (files);
    }

    /* Directory whose name ends in .png. */
    {
        g_autoptr(MockFileInfo) info = mock_file_info_new_local (directory_path, "image/png", G_FILE_TYPE_DIRECTORY);
        GList *files = g_list_append (NULL, info);
        g_assert_null (query_menu (provider, files));
        g_list_free (files);
    }

    /* Remote file. */
    {
        g_autoptr(MockFileInfo) info = mock_file_info_new_remote ("smb://server/share/photo.png", "image/png");
        GList *files = g_list_append (NULL, info);
        g_assert_null (query_menu (provider, files));
        g_list_free (files);
    }

    /* Mixed valid and invalid selection hides the action. */
    {
        g_autoptr(MockFileInfo) image = mock_file_info_new_local (image_path, "image/png", G_FILE_TYPE_REGULAR);
        g_autoptr(MockFileInfo) text = mock_file_info_new_local (text_path, "text/plain", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, image);
        files = g_list_append (files, text);
        g_assert_null (query_menu (provider, files));
        g_list_free (files);
    }

    /* A file that disappears after the menu was built is handled at activation. */
    {
        g_autoptr(MockFileInfo) missing = mock_file_info_new_local (missing_path, "image/png", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, missing);
        GList *items = query_menu (provider, files);
        g_list_free (files);
        assert_menu_item_identity (items);
        nautilus_menu_item_activate (items->data);
        nautilus_menu_item_list_free (items);
        g_usleep (50000);
        while (g_main_context_iteration (NULL, FALSE))
            ;
        g_assert_false (g_file_test (g_build_filename (dir, "missing-bw.png", NULL), G_FILE_TEST_EXISTS));
    }

    g_assert_cmpuint (count_dir_entries (dir), ==, 6);
    remove_temp_dir (dir);
}

static void
test_activate_single (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *source_path = g_build_filename (dir, "photo.png", NULL);
    g_autofree char *output_path = g_build_filename (dir, "photo-bw.png", NULL);

    write_test_image (source_path);

    g_autofree char *before = NULL;
    gsize before_length = 0;
    g_assert_true (g_file_get_contents (source_path, &before, &before_length, NULL));

    g_autoptr(NautilusMenuProvider) provider = new_provider ();

    GList *items;
    {
        g_autoptr(MockFileInfo) info = mock_file_info_new_local (source_path, "image/png", G_FILE_TYPE_REGULAR);
        GList *files = g_list_append (NULL, info);
        items = query_menu (provider, files);
        g_list_free (files);
    }

    assert_menu_item_identity (items);

    /* Free the item and file info immediately; the async task owns its paths. */
    nautilus_menu_item_activate (items->data);
    nautilus_menu_item_list_free (items);

    g_assert_true (wait_for_file (output_path, 10 * G_USEC_PER_SEC));
    g_assert_true (file_is_grayscale (output_path));

    g_autofree char *after = NULL;
    gsize after_length = 0;
    g_assert_true (g_file_get_contents (source_path, &after, &after_length, NULL));
    g_assert_cmpuint (before_length, ==, after_length);
    g_assert_cmpmem (before, before_length, after, after_length);

    g_assert_cmpuint (count_dir_entries (dir), ==, 2);
    remove_temp_dir (dir);
}

static void
test_activate_multiple (void)
{
    g_autofree char *dir = make_temp_dir ();
    g_autofree char *first_path = g_build_filename (dir, "first.png", NULL);
    g_autofree char *second_path = g_build_filename (dir, "second.png", NULL);
    g_autofree char *broken_path = g_build_filename (dir, "broken.png", NULL);
    g_autofree char *first_output = g_build_filename (dir, "first-bw.png", NULL);
    g_autofree char *second_output = g_build_filename (dir, "second-bw.png", NULL);
    g_autofree char *broken_output = g_build_filename (dir, "broken-bw.png", NULL);

    write_test_image (first_path);
    write_test_image (second_path);
    write_bytes (broken_path, "not an image", 12);

    g_autoptr(NautilusMenuProvider) provider = new_provider ();
    g_autoptr(MockFileInfo) first = mock_file_info_new_local (first_path, "image/png", G_FILE_TYPE_REGULAR);
    g_autoptr(MockFileInfo) second = mock_file_info_new_local (second_path, "image/png", G_FILE_TYPE_REGULAR);
    g_autoptr(MockFileInfo) broken = mock_file_info_new_local (broken_path, "image/png", G_FILE_TYPE_REGULAR);

    GList *files = g_list_append (NULL, first);
    files = g_list_append (files, second);
    files = g_list_append (files, broken);
    GList *items = query_menu (provider, files);
    g_list_free (files);

    assert_menu_item_identity (items);
    nautilus_menu_item_activate (items->data);
    nautilus_menu_item_list_free (items);

    g_assert_true (wait_for_file (first_output, 10 * G_USEC_PER_SEC));
    g_assert_true (wait_for_file (second_output, 10 * G_USEC_PER_SEC));
    g_assert_true (file_is_grayscale (first_output));
    g_assert_true (file_is_grayscale (second_output));

    /* Give the failing conversion time to finish and clean up. */
    g_usleep (100000);
    while (g_main_context_iteration (NULL, FALSE))
        ;
    g_assert_false (g_file_test (broken_output, G_FILE_TEST_EXISTS));
    g_assert_cmpuint (count_dir_entries (dir), ==, 5);

    remove_temp_dir (dir);
}

int
main (int    argc,
      char **argv)
{
    g_test_init (&argc, &argv, NULL);
    load_extension_module ();

    g_test_add_func ("/extension/menu-filtering", test_menu_filtering);
    g_test_add_func ("/extension/activate-single", test_activate_single);
    g_test_add_func ("/extension/activate-multiple", test_activate_multiple);

    return g_test_run ();
}
