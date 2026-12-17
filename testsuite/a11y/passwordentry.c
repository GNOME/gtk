#include <gtk/gtk.h>

#ifdef GTK_ACCESSIBILITY_ATSPI
# include "gtk/a11y/gtkatspiutilsprivate.h"
#endif

static void
password_entry_role (void)
{
  GtkWidget *widget = gtk_password_entry_new ();
  GtkWidget *window = gtk_window_new ();
#ifdef GTK_ACCESSIBILITY_ATSPI
  GtkATContext *context;
#endif
  g_object_ref_sink (widget);
  gtk_window_set_child (GTK_WINDOW (window), widget);

  gtk_test_accessible_assert_role (widget, GTK_ACCESSIBLE_ROLE_TEXT_BOX);

#ifdef GTK_ACCESSIBILITY_ATSPI
  /* password entries keep their dedicated AT-SPI role */
  context = gtk_accessible_get_at_context (GTK_ACCESSIBLE (widget));
  g_assert_cmpint (gtk_atspi_role_for_context (context), ==, ATSPI_ROLE_PASSWORD_TEXT);
  g_object_unref (context);
#endif

  gtk_window_set_child (GTK_WINDOW (window), NULL);
  g_object_unref (widget);
  g_object_unref (window);
}

static void
password_entry_properties (void)
{
  GtkWidget *widget = gtk_password_entry_new ();
  g_object_ref_sink (widget);

  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_PLACEHOLDER, NULL);
  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_READ_ONLY, FALSE);

  g_object_set (widget, "placeholder-text", "Hello", NULL);
  gtk_editable_set_editable (GTK_EDITABLE (widget), FALSE);

  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_PLACEHOLDER, "Hello");
  gtk_test_accessible_assert_property (widget, GTK_ACCESSIBLE_PROPERTY_READ_ONLY, TRUE);

  g_object_unref (widget);
}

int
main (int argc, char *argv[])
{
  gtk_test_init (&argc, &argv, NULL);

  g_test_add_func ("/a11y/passwordentry/role", password_entry_role);
  g_test_add_func ("/a11y/passwordentry/properties", password_entry_properties);

  return g_test_run ();
}
