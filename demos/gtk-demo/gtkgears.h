#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

enum {
  GTK_GEARS_X_AXIS,
  GTK_GEARS_Y_AXIS,
  GTK_GEARS_Z_AXIS,

  GTK_GEARS_N_AXIS
};

#define GTK_TYPE_GEARS      (gtk_gears_get_type ())
G_DECLARE_FINAL_TYPE (GtkGears, gtk_gears, GTK, GEARS, GtkGLArea)

GtkWidget *gtk_gears_new           (void);
void       gtk_gears_set_axis      (GtkGears *gears,
                                    int       axis,
                                    double    value);
double     gtk_gears_get_axis      (GtkGears *gears,
                                    int       axis);
void       gtk_gears_set_fps_label (GtkGears *gears,
                                    GtkLabel *label);


G_END_DECLS
