#include <gtk/gtk.h>

void
print_attribute (PangoAttribute *attr, GString *string)
{
  GEnumClass *class;
  GEnumValue *value;
  PangoAttrString *str;
  PangoAttrLanguage *lang;
  PangoAttrInt *integer;
  PangoAttrFloat *flt;
  PangoAttrFontDesc *font;
  PangoAttrColor *color;
  PangoAttrShape *shape;

  g_string_append_printf (string, "[%d,%d]", attr->start_index, attr->end_index);

  class = g_type_class_ref (pango_attr_type_get_type ());
  value = g_enum_get_value (class, attr->klass->type);
  g_string_append_printf (string, "%s=", value->value_nick);
  g_type_class_unref (class);

  if ((str = pango_attribute_as_string (attr)) != NULL)
    g_string_append (string, str->value);
  else if ((lang = pango_attribute_as_language (attr)) != NULL)
    g_string_append (string, pango_language_to_string (lang->value));
  else if ((integer = pango_attribute_as_int (attr)) != NULL)
    g_string_append_printf (string, "%d", integer->value);
  else if ((flt = pango_attribute_as_float (attr)) != NULL)
    {
        char val[20];

        g_ascii_formatd (val, 20, "%f", flt->value);
        g_string_append (string, val);
     }
  else if ((font = pango_attribute_as_font_desc (attr)) != NULL)
    {
      char *text = pango_font_description_to_string (font->desc);
      g_string_append (string, text);
      g_free (text);
    }
  else if ((color = pango_attribute_as_color (attr)) != NULL)
    {
      char *text = pango_color_to_string (&color->color);
      g_string_append (string, text);
      g_free (text);
    }
  else if ((shape = pango_attribute_as_shape (attr)) != NULL)
    {
      g_assert_true (shape != NULL);
      g_string_append_printf (string, "shape");
    }
  else
    g_assert_not_reached ();
}

void
print_attr_list (PangoAttrList *attrs, GString *string)
{
  PangoAttrIterator *iter;

  if (!attrs)
    return;

  iter = pango_attr_list_get_iterator (attrs);
  do {
    int start, end;
    GSList *list, *l;

    pango_attr_iterator_range (iter, &start, &end);
    list = pango_attr_iterator_get_attrs (iter);
    if (list)
      g_string_append_printf (string, "range %d %d\n", start, end);
    for (l = list; l; l = l->next)
      {
        PangoAttribute *attr = l->data;
        print_attribute (attr, string);
        g_string_append (string, "\n");
      }
    g_slist_free_full (list, (GDestroyNotify)pango_attribute_destroy);
  } while (pango_attr_iterator_next (iter));

  pango_attr_iterator_destroy (iter);
}

static void
test_label_markup (void)
{
  GtkWidget *window;
  GtkWidget *label;
  PangoAttrList *attrs;
  GString *str;
  const char *text;

  window = gtk_window_new ();
  label = gtk_label_new ("");

  gtk_window_set_child (GTK_WINDOW (window), label);
  gtk_window_set_mnemonics_visible (GTK_WINDOW (window), TRUE);

  gtk_label_set_use_underline (GTK_LABEL (label), TRUE);
  gtk_label_set_use_markup (GTK_LABEL (label), TRUE);
  gtk_label_set_label (GTK_LABEL (label), "<a href=\"test\"><span font_style=\"italic\">abc</span> _def</a>");

  g_assert_cmpuint (gtk_label_get_mnemonic_keyval (GTK_LABEL (label)), ==, 'd');

  text = pango_layout_get_text (gtk_label_get_layout (GTK_LABEL (label)));
  g_assert_cmpstr (text, ==, "abc def");

  attrs = pango_layout_get_attributes (gtk_label_get_layout (GTK_LABEL (label)));
  str = g_string_new ("");
  print_attr_list (attrs, str);

  g_assert_cmpstr (str->str, ==,
    "range 0 3\n"
    "[0,4]underline=5\n"
    "[0,-1]skip-ink=1\n"
    "[0,8]foreground=#1b1b6a6acbcb\n"
    "[0,3]style=2\n"
    "range 3 4\n"
    "[0,4]underline=5\n"
    "[0,-1]skip-ink=1\n"
    "[0,8]foreground=#1b1b6a6acbcb\n"
    "range 4 5\n"
    "[0,-1]skip-ink=1\n"
    "[0,8]foreground=#1b1b6a6acbcb\n"
    "[4,5]underline=3\n"
    "range 5 8\n"
    "[0,-1]skip-ink=1\n"
    "[0,8]foreground=#1b1b6a6acbcb\n"
    "[5,8]underline=5\n"
    "range 8 2147483647\n"
    "[0,-1]skip-ink=1\n");

  gtk_window_set_mnemonics_visible (GTK_WINDOW (window), FALSE);

  text = pango_layout_get_text (gtk_label_get_layout (GTK_LABEL (label)));
  g_assert_cmpstr (text, ==, "abc def");

  attrs = pango_layout_get_attributes (gtk_label_get_layout (GTK_LABEL (label)));
  g_string_set_size (str, 0);
  print_attr_list (attrs, str);

  g_assert_cmpstr (str->str, ==,
    "range 0 3\n"
    "[0,7]underline=5\n"
    "[0,-1]skip-ink=1\n"
    "[0,7]foreground=#1b1b6a6acbcb\n"
    "[0,3]style=2\n"
    "range 3 7\n"
    "[0,7]underline=5\n"
    "[0,-1]skip-ink=1\n"
    "[0,7]foreground=#1b1b6a6acbcb\n"
    "range 7 2147483647\n"
    "[0,-1]skip-ink=1\n");

  gtk_window_set_mnemonics_visible (GTK_WINDOW (window), TRUE);
  gtk_label_set_use_underline (GTK_LABEL (label), FALSE);

  text = pango_layout_get_text (gtk_label_get_layout (GTK_LABEL (label)));
  g_assert_cmpstr (text, ==, "abc _def");

  attrs = pango_layout_get_attributes (gtk_label_get_layout (GTK_LABEL (label)));
  g_string_set_size (str, 0);
  print_attr_list (attrs, str);

  g_assert_cmpstr (str->str, ==,
    "range 0 3\n"
    "[0,8]underline=5\n"
    "[0,-1]skip-ink=1\n"
    "[0,8]foreground=#1b1b6a6acbcb\n"
    "[0,3]style=2\n"
    "range 3 8\n"
    "[0,8]underline=5\n"
    "[0,-1]skip-ink=1\n"
    "[0,8]foreground=#1b1b6a6acbcb\n"
    "range 8 2147483647\n"
    "[0,-1]skip-ink=1\n");

  g_string_free (str, TRUE);

  gtk_window_destroy (GTK_WINDOW (window));
}

static void
test_label_underline (void)
{
  GtkWidget *window;
  GtkWidget *label;

  window = gtk_window_new ();

  label = gtk_label_new ("");

  gtk_window_set_child (GTK_WINDOW (window), label);
  gtk_window_set_mnemonics_visible (GTK_WINDOW (window), TRUE);

  gtk_label_set_use_markup (GTK_LABEL (label), FALSE);
  gtk_label_set_use_underline (GTK_LABEL (label), TRUE);
  gtk_label_set_label (GTK_LABEL (label), "tes_t & no markup <<");

  g_assert_cmpint (gtk_label_get_mnemonic_keyval (GTK_LABEL (label)), ==, GDK_KEY_t);

  gtk_window_destroy (GTK_WINDOW (window));
}

static void
test_label_parse_more (void)
{
  struct {
    const char *input;
    gboolean use_underline;
    gboolean use_markup;
    const char *text;
    guint accel;
  } tests[] = {
    { "tes_t m__e mo_re", TRUE, FALSE, "test m_e more", GDK_KEY_t },
    { "test m__e mo_re", TRUE, FALSE, "test m_e more", GDK_KEY_r },
    { "tes_t m__e mo_re", FALSE, FALSE, "tes_t m__e mo_re", GDK_KEY_VoidSymbol },
    { "test m__e more", TRUE, FALSE, "test m_e more", GDK_KEY_VoidSymbol },
    { "<span font='test_font'>test <a href='bla'>w_ith</a> bla</span>", TRUE, TRUE, "test with bla", GDK_KEY_i },
    { "<span font='test_font'>test <a href='bla'>w_ith</a> bla</span>", FALSE, TRUE, "test w_ith bla", GDK_KEY_VoidSymbol },
    { "<span font='test_font'>test <a href='bla'>with</a> bla</span>", TRUE, TRUE, "test with bla", GDK_KEY_VoidSymbol },
  };
  GtkWidget *label;

  label = gtk_label_new ("");

  for (int i = 0; i < G_N_ELEMENTS (tests); i++)
    {
      gtk_label_set_use_underline (GTK_LABEL (label), tests[i].use_underline);
      gtk_label_set_use_markup (GTK_LABEL (label), tests[i].use_markup);
      gtk_label_set_label (GTK_LABEL (label), tests[i].input);

      g_assert_cmpstr (gtk_label_get_label (GTK_LABEL (label)), ==, tests[i].input);
      g_assert_cmpstr (gtk_label_get_text (GTK_LABEL (label)), ==, tests[i].text);
      g_assert_cmpuint (gtk_label_get_mnemonic_keyval (GTK_LABEL (label)), ==, tests[i].accel);
    }

  g_object_ref_sink (label);
  g_object_unref (label);
}

/* Scenario: attributes set on a markup label can be taken away again
 *   Given a label whose text was set with markup, so it carries attributes
 *     of its own, and a background attribute applied on top with
 *     gtk_label_set_attributes()
 *   When the attributes are replaced by an empty list and the layout is
 *     rendered again
 *   Then the layout no longer carries the background attribute, the same as
 *     for a label whose text was set as plain text
 */
static void
test_label_set_attributes_clears (void)
{
  const char *labels[] = { "plain", "markup" };

  for (unsigned int i = 0; i < G_N_ELEMENTS (labels); i++)
    {
      GtkWidget *label = gtk_label_new (NULL);
      PangoAttrList *attrs;
      PangoLayout *layout;
      char *text;

      if (i == 0)
        gtk_label_set_text (GTK_LABEL (label), "Hello there");
      else
        gtk_label_set_markup (GTK_LABEL (label), "Hello <b>there</b>");

      g_object_ref_sink (label);

      attrs = pango_attr_list_new ();
      pango_attr_list_insert (attrs, pango_attr_background_new (65535, 0, 0));
      gtk_label_set_attributes (GTK_LABEL (label), attrs);
      pango_attr_list_unref (attrs);

      /* Render the layout, as a draw would. */
      layout = gtk_label_get_layout (GTK_LABEL (label));
      g_assert_nonnull (pango_layout_get_attributes (layout));

      attrs = pango_attr_list_new ();
      gtk_label_set_attributes (GTK_LABEL (label), attrs);
      pango_attr_list_unref (attrs);

      layout = gtk_label_get_layout (GTK_LABEL (label));
      attrs = pango_layout_get_attributes (layout);
      text = attrs ? pango_attr_list_to_string (attrs) : g_strdup ("");

      g_assert_null (strstr (text, "background"));

      g_free (text);
      g_object_unref (label);
    }
}

static void
collect_underline_bounds (GskRenderNode *node,
                          GArray        *bounds)
{
  if (gsk_render_node_get_node_type (node) == GSK_COLOR_NODE)
    {
      graphene_rect_t rect;

      gsk_render_node_get_bounds (node, &rect);
      g_array_append_val (bounds, rect);
    }
  else if (gsk_render_node_get_node_type (node) == GSK_CONTAINER_NODE)
    {
      for (guint i = 0; i < gsk_container_node_get_n_children (node); i++)
        collect_underline_bounds (gsk_container_node_get_child (node, i), bounds);
    }
}

static void
test_label_skip_ink (void)
{
  GtkWidget *label = g_object_ref_sink (gtk_label_new (NULL));
  GtkSnapshot *snapshot = gtk_snapshot_new ();
  GdkRGBA color = { 0, 0, 0, 1 };
  GskRenderNode *node;
  GArray *bounds = g_array_new (FALSE, FALSE, sizeof (graphene_rect_t));
  PangoFontMap *fontmap;
  GError *error = NULL;
  float previous_end = 0;
  gboolean has_gap = FALSE;

  fontmap = pango_context_get_font_map (gtk_widget_get_pango_context (label));
  pango_font_map_add_font_file (fontmap,
                                g_test_get_filename (G_TEST_DIST, "../gsk/fonts/Cantarell-VF.otf", NULL),
                                &error);
  g_assert_no_error (error);

  gtk_label_set_markup (GTK_LABEL (label),
                        "<span font='Cantarell 32' underline='single'>AgypA</span>");
  gtk_snapshot_append_layout (snapshot, gtk_label_get_layout (GTK_LABEL (label)), &color);
  node = gtk_snapshot_free_to_node (snapshot);
  g_assert_nonnull (node);

  collect_underline_bounds (node, bounds);
  g_assert_cmpuint (bounds->len, >, 1);

  for (guint i = 0; i < bounds->len; i++)
    {
      graphene_rect_t *rect = &g_array_index (bounds, graphene_rect_t, i);

      g_assert_cmpfloat (rect->size.width, >, 0);
      if (i > 0 && rect->origin.x > previous_end)
        has_gap = TRUE;
      previous_end = rect->origin.x + rect->size.width;
    }

  g_assert_true (has_gap);
  g_array_unref (bounds);
  gsk_render_node_unref (node);
  g_object_unref (label);
}

int
main (int argc, char *argv[])
{
  gtk_test_init (&argc, &argv);

  g_test_add_func ("/label/markup-parse", test_label_markup);
  g_test_add_func ("/label/underline-parse", test_label_underline);
  g_test_add_func ("/label/parse-more", test_label_parse_more);
  g_test_add_func ("/label/set-attributes-clears", test_label_set_attributes_clears);
  g_test_add_func ("/label/skip-ink", test_label_skip_ink);

  return g_test_run ();
}
