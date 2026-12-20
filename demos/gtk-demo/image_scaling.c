/* Image Scaling
 * #Keywords: zoom, scale, filter, action, menu
 *
 * The custom widget we create here is similar to a GtkPicture,
 * but allows setting a zoom level and filtering mode for the
 * displayed paintable.
 *
 * It also demonstrates how to add a context menu to a custom
 * widget and connect it with widget actions.
 *
 * The context menu has items to change the zoom level.
 */

#include <gtk/gtk.h>
#include "imageview.h"


static GtkWidget *window = NULL;
static GCancellable *cancellable = NULL;

static void
load_texture (GTask        *task,
              gpointer      source_object,
              gpointer      task_data,
              GCancellable *cable)
{
  GFile *file = task_data;
  GdkTexture *texture;
  GError *error = NULL;

  texture = gdk_texture_new_from_file (file, &error);

  if (texture)
    g_task_return_pointer (task, texture, g_object_unref);
  else
    g_task_return_error (task, error);
}

static void
set_wait_cursor (GtkWidget *widget)
{
  gtk_widget_set_cursor_from_name (GTK_WIDGET (gtk_widget_get_root (widget)), "wait");
}

static void
unset_wait_cursor (GtkWidget *widget)
{
  gtk_widget_set_cursor (GTK_WIDGET (gtk_widget_get_root (widget)), NULL);
}

static void
texture_loaded (GObject      *source,
                GAsyncResult *result,
                gpointer      data)
{
  GdkTexture *texture;
  char *basename, *title;
  GError *error = NULL;

  texture = g_task_propagate_pointer (G_TASK (result), &error);

  if (!texture)
    {
      g_print ("%s\n", error->message);
      g_error_free (error);
      return;
    }

  if (!window)
    {
      g_object_unref (texture);
      return;
    }

  unset_wait_cursor (GTK_WIDGET (data));

  basename = g_file_get_basename (G_FILE (g_task_get_task_data (G_TASK (result))));
  title = g_strdup_printf ("%s (%d × %d)",
                           basename,
                           gdk_texture_get_width (texture),
                           gdk_texture_get_height (texture));
  gtk_window_set_title (GTK_WINDOW (window), title);
  g_free (title);
  g_free (basename);

  g_object_set (G_OBJECT (data), "texture", texture, NULL);
}

static void
open_file_async (GFile     *file,
                 GtkWidget *demo)
{
  GTask *task;

  set_wait_cursor (demo);

  task = g_task_new (demo, cancellable, texture_loaded, demo);
  g_task_set_source_tag (task, open_file_async);
  g_task_set_task_data (task, g_object_ref (file), g_object_unref);
  g_task_run_in_thread (task, load_texture);
  g_object_unref (task);
}

static void
close_popover (GtkWidget *button)
{
  GtkWidget *popover;

  if (!button)
    return;

  popover = gtk_widget_get_ancestor (button, GTK_TYPE_POPOVER);

  if (popover)
    gtk_popover_popdown (GTK_POPOVER (popover));
}

static void
open_portland_rose (GtkWidget *demo,
                    GtkWidget *button)
{
  GFile *file;

  close_popover (button);

  file = g_file_new_for_uri ("resource:///transparent/portland-rose.jpg");
  open_file_async (file, demo);
  g_object_unref (file);
}

static void
open_tirana_rose (GtkWidget *demo,
                  GtkWidget *button)
{
  GFile *file;

  close_popover (button);

  file = g_file_new_for_uri ("resource:///image_scaling/tirana-rose.jpg");
  open_file_async (file, demo);
  g_object_unref (file);
}

static void
open_large_image (GtkWidget *demo,
                  GtkWidget *button)
{
  GFile *file;

  close_popover (button);

  file = g_file_new_for_uri ("resource:///org/gtk/Demo4/large-image.png");
  open_file_async (file, demo);
  g_object_unref (file);
}

static void
open_zone_plate (GtkWidget *demo,
                 GtkWidget *button)
{
  const gsize w = 1920;
  const gsize h = 1080;
  guint8 *data;
  gsize y, x;
  float k;
  GBytes *bytes;
  GdkMemoryTextureBuilder *builder;
  GdkTexture *texture;
  char *title;

  close_popover (button);

  k = 0.5f / MAX (w, h);

  data = g_malloc (w * h);
  for (y = 0; y < h; y++)
    {
      for (x = 0; x < w; x++)
        {
          float r = hypotf (2.0f * x - w, 2.0f * y - h);
          data[y * w + x] = round ((1 + cos (k * r * r)) / 2 * 255);
        }
    }
  bytes = g_bytes_new_take (data, w * h);

  builder = gdk_memory_texture_builder_new ();
  gdk_memory_texture_builder_set_bytes (builder, bytes);
  g_bytes_unref (bytes);

  gdk_memory_texture_builder_set_stride (builder, w);
  gdk_memory_texture_builder_set_width (builder, w);
  gdk_memory_texture_builder_set_height (builder, h);
  gdk_memory_texture_builder_set_format (builder, GDK_MEMORY_G8);
  texture = gdk_memory_texture_builder_build (builder);
  g_object_unref (builder);

  title = g_strdup_printf ("Zone plate (%d × %d)",
                           gdk_texture_get_width (texture),
                           gdk_texture_get_height (texture));
  gtk_window_set_title (GTK_WINDOW (window), title);
  free (title);

  g_object_set (G_OBJECT (demo), "texture", texture, NULL);
  g_object_unref (texture);

}

static void
open_concentric_rays (GtkWidget *demo,
                      GtkWidget *button)
{
  const gsize w = 1920;
  const gsize h = 1080;
#define n 720
  GskRenderNode *node;
  GdkTexture *texture;
  GskColorStop stops[n + 1];
  GtkSnapshot *snapshot;
  gsize i;
  char *title;

  close_popover (button);

  snapshot = gtk_snapshot_new ();

  for (i = 0; i < G_N_ELEMENTS (stops); i++)
    {
      stops[i].offset = (float) i / (G_N_ELEMENTS (stops) - 1);
      stops[i].color.red = i % 2;
      stops[i].color.green = i % 2;
      stops[i].color.blue = i % 2;
      stops[i].color.alpha = 1.0;
    }
  gtk_snapshot_append_conic_gradient (snapshot,
                                      &GRAPHENE_RECT_INIT (0, 0, w, h),
                                      &GRAPHENE_POINT_INIT (w / 2.f, h / 2.f),
                                      0.0,
                                      stops,
                                      G_N_ELEMENTS (stops));
  /* overlay gray to cover the bad conic gradient impl */
  gtk_snapshot_append_radial_gradient (snapshot,
                             &GRAPHENE_RECT_INIT (w / 2.f - n / 8.f, h /2.f - n / 8.f, n / 4.f, n / 4.f),
                             &GRAPHENE_POINT_INIT (w / 2.f, h / 2.f),
                             n / 3.f, n / 3.f,
                             0, 1,
                             (GskColorStop[2]) { { 0.2, { 0.5, 0.5, 0.5, 1 } }, 
                                                 { 1, { 0, 0, 0, 0 } } },
                             2);
  node = gtk_snapshot_free_to_node (snapshot);

  texture = gsk_renderer_render_texture (gtk_native_get_renderer (gtk_widget_get_native (demo)), node, NULL);

  title = g_strdup_printf ("Concentric rays (%d × %d)",
                           gdk_texture_get_width (texture),
                           gdk_texture_get_height (texture));
  gtk_window_set_title (GTK_WINDOW (window), title);
  free (title);

  g_object_set (G_OBJECT (demo), "texture", texture, NULL);

  g_object_unref (texture);
  gsk_render_node_unref (node);
}

static void
file_opened (GObject      *source,
             GAsyncResult *result,
             void         *data)
{
  GFile *file;
  GError *error = NULL;

  file = gtk_file_dialog_open_finish (GTK_FILE_DIALOG (source), result, &error);

  if (!file)
    {
      g_print ("%s\n", error->message);
      g_error_free (error);
      return;
    }

  open_file_async (file, data);

  g_object_unref (file);
}

static void
open_file (GtkWidget *picker,
           GtkWidget *demo)
{
  GtkWindow *parent = GTK_WINDOW (gtk_widget_get_root (picker));
  GtkFileDialog *dialog;
  GtkFileFilter *filter;
  GListStore *filters;

  close_popover (picker);

  dialog = gtk_file_dialog_new ();

  filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (filter, "Images");
G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  gtk_file_filter_add_pixbuf_formats (filter);
G_GNUC_END_IGNORE_DEPRECATIONS
  filters = g_list_store_new (GTK_TYPE_FILE_FILTER);
  g_list_store_append (filters, filter);
  g_object_unref (filter);

  gtk_file_dialog_set_filters (dialog, G_LIST_MODEL (filters));
  g_object_unref (filters);

  gtk_file_dialog_open (dialog, parent, NULL, file_opened, demo);

  g_object_unref (dialog);
}

static gboolean
transform_to (GBinding     *binding,
              const GValue *src,
              GValue       *dest,
              gpointer      user_data)
{
  double from;
  float to;

  from = g_value_get_double (src);
  to = (float) pow (2., from);
  g_value_set_float (dest, to);

  return TRUE;
}

static gboolean
transform_from (GBinding     *binding,
                const GValue *src,
                GValue       *dest,
                gpointer      user_data)
{
  float to;
  double from;

  to = g_value_get_float (src);
  from = log2 (to);
  g_value_set_double (dest, from);

  return TRUE;
}

static gboolean
rotation_to (GBinding     *binding,
             const GValue *src,
             GValue       *dest,
             gpointer      user_data)
{
  unsigned int from;

  from = g_value_get_uint (src);
  g_value_set_float (dest, 90.f * from);

  return TRUE;
}

static gboolean
rotation_from (GBinding     *binding,
               const GValue *src,
               GValue       *dest,
               gpointer      user_data)
{
  float to;

  to = g_value_get_float (src);
  g_value_set_uint (dest, (unsigned int) (to / 90.f));

  return TRUE;
}

static void
free_cancellable (gpointer data)
{
  g_cancellable_cancel (cancellable);
  g_clear_object (&cancellable);
}

static gboolean
cancel_load (GtkWidget *widget,
             GVariant  *args,
             gpointer   data)
{
  unset_wait_cursor (widget);
  g_cancellable_cancel (G_CANCELLABLE (data));
  g_cancellable_reset (G_CANCELLABLE (data));
  return TRUE;
}

GtkWidget *
do_image_scaling (GtkWidget *do_widget)
{
  if (!window)
    {
      GtkBuilderScope *scope;
      GtkBuilder *builder;
      GError *error = NULL;
      GtkEventController *controller;
      GtkAdjustment *adjustment;
      GtkWidget *widget, *rotation;

      g_type_ensure (image_view_get_type ());

      scope = gtk_builder_cscope_new ();
      gtk_builder_cscope_add_callback (scope, open_file);
      gtk_builder_cscope_add_callback (scope, open_portland_rose);
      gtk_builder_cscope_add_callback (scope, open_tirana_rose);
      gtk_builder_cscope_add_callback (scope, open_large_image);
      gtk_builder_cscope_add_callback (scope, open_zone_plate);
      gtk_builder_cscope_add_callback (scope, open_concentric_rays);

      builder = gtk_builder_new ();
      gtk_builder_set_scope (builder, scope);

      if (!gtk_builder_add_from_resource (builder, "/image_scaling/image_scaling.ui", &error))
        {
          g_error ("%s", error->message);
          return NULL;
        }

      window = GTK_WIDGET (gtk_builder_get_object (builder, "window"));
      g_object_add_weak_pointer (G_OBJECT (window), (gpointer *) &window);

      cancellable = g_cancellable_new ();
      g_object_set_data_full (G_OBJECT (window), "cancellable",
                              cancellable, free_cancellable);

      controller = gtk_shortcut_controller_new ();
      gtk_shortcut_controller_add_shortcut (GTK_SHORTCUT_CONTROLLER (controller),
                                            gtk_shortcut_new (
                                                gtk_keyval_trigger_new (GDK_KEY_Escape, 0),
                                                gtk_callback_action_new (cancel_load, cancellable, NULL)
                                                ));
      gtk_shortcut_controller_set_scope (GTK_SHORTCUT_CONTROLLER (controller),
                                         GTK_SHORTCUT_SCOPE_GLOBAL);
      gtk_widget_add_controller (window, controller);

      adjustment = GTK_ADJUSTMENT (gtk_builder_get_object (builder, "zoom"));
      widget = GTK_WIDGET (gtk_builder_get_object (builder, "image_view"));
      g_object_bind_property_full (adjustment, "value",
                                   widget, "scale",
                                   G_BINDING_BIDIRECTIONAL,
                                   transform_to,
                                   transform_from,
                                   NULL, NULL);

      adjustment = GTK_ADJUSTMENT (gtk_builder_get_object (builder, "scale"));
      g_object_bind_property (adjustment, "value",
                              widget, "scale",
                              G_BINDING_BIDIRECTIONAL);

      rotation = GTK_WIDGET (gtk_builder_get_object (builder, "rotation"));
      g_object_bind_property_full (rotation, "selected",
                                   widget, "angle",
                                   G_BINDING_BIDIRECTIONAL,
                                   rotation_to,
                                   rotation_from,
                                   NULL, NULL);

      g_object_unref (builder);
      g_object_unref (scope);

      open_portland_rose (widget, NULL);
    }

  if (!gtk_widget_get_visible (window))
    gtk_widget_set_visible (window, TRUE);
  else
    {
      gtk_window_destroy (GTK_WINDOW (window));
    }

  return window;
}
