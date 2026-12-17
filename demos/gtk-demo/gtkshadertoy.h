#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define GTK_TYPE_SHADERTOY      (gtk_shadertoy_get_type ())
G_DECLARE_FINAL_TYPE (GtkShadertoy, gtk_shadertoy, GTK, SHADERTOY, GtkGLArea)

GtkWidget  *gtk_shadertoy_new              (void);
const char *gtk_shadertoy_get_image_shader (GtkShadertoy *shadertoy);
void        gtk_shadertoy_set_image_shader (GtkShadertoy *shadertoy,
                                            const char   *shader);

G_END_DECLS
