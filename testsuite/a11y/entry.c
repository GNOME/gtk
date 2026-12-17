#include <gtk/gtk.h>

#ifdef GTK_ACCESSIBILITY_ATSPI
# include "gtk/a11y/gtkatspiutilsprivate.h"
#endif

static void
entry_role (void)
{
  GtkWidget *widget = gtk_entry_new ();
  GtkWidget *window = gtk_window_new ();
#ifdef GTK_ACCESSIBILITY_ATSPI
  GtkATContext *context;
#endif
  g_object_ref_sink (widget);
  gtk_window_set_child (GTK_WINDOW (window), widget);

  gtk_test_accessible_assert_role (widget, GTK_ACCESSIBLE_ROLE_TEXT_BOX);

#ifdef GTK_ACCESSIBILITY_ATSPI
  /* single-line text boxes are exposed as entries on AT-SPI */
  context = gtk_accessible_get_at_context (GTK_ACCESSIBLE (widget));
  g_assert_cmpint (gtk_atspi_role_for_context (context), ==, ATSPI_ROLE_ENTRY);
  g_object_unref (context);
#endif

  gtk_window_set_child (GTK_WINDOW (window), NULL);
  g_object_unref (widget);
  g_object_unref (window);
}

static void
entry_properties (void)
{
  GtkWidget *widget = gtk_entry_new ();
  g_object_ref_sink (widget);

  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_PLACEHOLDER, NULL);
  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_READ_ONLY, FALSE);

  gtk_entry_set_placeholder_text (GTK_ENTRY (widget), "Hello");
  gtk_editable_set_editable (GTK_EDITABLE (widget), FALSE);

  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_PLACEHOLDER, "Hello");
  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_READ_ONLY, TRUE);

  g_object_unref (widget);
}

int
main (int argc, char *argv[])
{
  gtk_test_init (&argc, &argv, NULL);

  g_test_add_func ("/a11y/entry/role", entry_role);
  g_test_add_func ("/a11y/entry/properties", entry_properties);

  return g_test_run ();
}
