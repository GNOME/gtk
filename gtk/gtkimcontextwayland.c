/* GTK - The GIMP Toolkit
 * Copyright (C) 2017 Red Hat, Inc.
 * Copyright (C) 2018 Purism SPC
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library. If not, see <http://www.gnu.org/licenses/>.
 */

#include "config.h"

#include <string.h>
#include <wayland-client-protocol.h>

#include "gtk/gtkcsscolorvalueprivate.h"
#include "gtk/gtkcssstyleprivate.h"
#include "gtk/gtkimcontextprivate.h"
#include "gtk/gtkimcontextwaylandprivate.h"
#include "gtk/gtkimmoduleprivate.h"
#include "gtk/gtkwidgetprivate.h"

#include "gdk/wayland/gdkwayland.h"
#include "text-input-unstable-v3-client-protocol.h"

#define TEXT_INPUT_SUPPORTED_PROTOCOL_VERSION 2

typedef struct _GtkIMContextWaylandGlobal GtkIMContextWaylandGlobal;
typedef struct _GtkIMContextWayland GtkIMContextWayland;
typedef struct _GtkIMContextWaylandClass GtkIMContextWaylandClass;
typedef struct _GtkIMContextPreeditSegment GtkIMContextPreeditSegment;

struct _GtkIMContextWaylandGlobal
{
  GdkDisplay *gdk_display;
  struct wl_display *display;
  struct wl_registry *registry;
#ifdef WL_FIXES_ACK_GLOBAL_REMOVE
  struct wl_fixes *fixes;
#endif
  uint32_t text_input_manager_wl_id;
  struct zwp_text_input_manager_v3 *text_input_manager;
  struct zwp_text_input_v3 *text_input;

  GtkIMContext *current;

  /* The input-method.enter event may happen before or after GTK focus-in,
   * so the context may not exist at the time. Same for leave and focus-out. */
  gboolean focused;

  guint serial;
  guint done_serial;
};

struct _GtkIMContextWaylandClass
{
  GtkIMContextClass parent_class;
};

struct _GtkIMContextPreeditSegment
{
  unsigned int hint_flags;
  int start_idx;
  int end_idx;
};

struct preedit {
  char *text;
  int cursor_begin;
  int cursor_end;
  GArray *style_hints;
};

struct surrounding_delete {
  guint before_length;
  guint after_length;
};

struct _GtkIMContextWayland
{
  GtkIMContext parent_instance;
  GtkWidget *widget;

  GHashTable *style_css_nodes;

  struct {
    char *text;
    int cursor_idx;
    int anchor_idx;
  } surrounding;

  enum zwp_text_input_v3_change_cause surrounding_change;

  struct surrounding_delete pending_surrounding_delete;

  struct preedit current_preedit;
  struct preedit pending_preedit;

  char *pending_commit;

  uint32_t pending_action;

  gulong after_layout_id;

  cairo_rectangle_int_t cursor_rect;
  cairo_rectangle_int_t surface_cursor_rect;
  guint use_preedit : 1;
};

static void gtk_im_context_wayland_focus_out (GtkIMContext *context);

static void commit_state (GtkIMContextWayland *context);
static void notify_surrounding_text (GtkIMContextWayland *context);
static void notify_cursor_location (GtkIMContextWayland *context);
static void notify_content_type (GtkIMContextWayland *context);

G_DEFINE_TYPE_WITH_CODE (GtkIMContextWayland, gtk_im_context_wayland, GTK_TYPE_IM_CONTEXT,
                         gtk_im_module_ensure_extension_point ();
                         g_io_extension_point_implement (GTK_IM_MODULE_EXTENSION_POINT_NAME,
                                                         g_define_type_id,
                                                         "wayland",
                                                         100));

#define GTK_IM_CONTEXT_WAYLAND(obj) (G_TYPE_CHECK_INSTANCE_CAST ((obj), gtk_im_context_wayland_get_type (), GtkIMContextWayland))

static GtkIMContextWaylandGlobal *
gtk_im_context_wayland_global_get (GdkDisplay *display);

static GtkIMContextWaylandGlobal *
gtk_im_context_wayland_get_global (GtkIMContextWayland *self)
{
  GtkIMContextWaylandGlobal *global;

  if (self->widget == NULL)
    return NULL;

  global = gtk_im_context_wayland_global_get (gtk_widget_get_display (self->widget));
  if (global->current != GTK_IM_CONTEXT (self))
    return NULL;
  if (global->text_input == NULL)
    return NULL;

  return global;
}

struct wl_proxy *
gtk_im_context_wayland_get_text_protocol (GdkDisplay *display)
{
  GtkIMContextWaylandGlobal *global;

  global = gtk_im_context_wayland_global_get (display);

  if (!global)
    return NULL;

  return (struct wl_proxy *) global->text_input;
}

static void
notify_handled_actions (GtkIMContextWayland *context)
{
  GtkIMContextWaylandGlobal *global;
  struct wl_array array;

  global = gtk_im_context_wayland_get_global (context);

  if (zwp_text_input_v3_get_version (global->text_input) <
      ZWP_TEXT_INPUT_V3_SET_AVAILABLE_ACTIONS_SINCE_VERSION)
    return;

  wl_array_init (&array);
  zwp_text_input_v3_set_available_actions (global->text_input, &array);
  wl_array_release (&array);
}

static void
notify_im_change (GtkIMContextWayland                 *context,
                  enum zwp_text_input_v3_change_cause  cause)
{
  GtkIMContextWaylandGlobal *global;
  gboolean result;

  global = gtk_im_context_wayland_get_global (context);
  if (global == NULL)
    return;

  context->surrounding_change = cause;

  g_signal_emit_by_name (global->current, "retrieve-surrounding", &result);
  notify_surrounding_text (context);
  notify_content_type (context);
  notify_cursor_location (context);
  notify_handled_actions (context);
  commit_state (context);
}

static void
text_input_preedit (void                     *data,
                    struct zwp_text_input_v3 *text_input,
                    const char               *text,
                    int                       cursor_begin,
                    int                       cursor_end)
{
  GtkIMContextWayland *context;
  GtkIMContextWaylandGlobal *global = data;

  if (!global->current)
    return;

  context = GTK_IM_CONTEXT_WAYLAND (global->current);

  g_free (context->pending_preedit.text);
  context->pending_preedit.text = g_strdup (text);
  context->pending_preedit.cursor_begin = cursor_begin;
  context->pending_preedit.cursor_end = cursor_end;
}

static void
text_input_preedit_apply (GtkIMContextWaylandGlobal *global)
{
  GtkIMContextWayland *context;
  gboolean state_change;
  struct preedit defaults = {0};

  if (!global->current)
    return;

  context = GTK_IM_CONTEXT_WAYLAND (global->current);
  if (context->pending_preedit.text == NULL &&
      context->current_preedit.text == NULL)
    return;

  state_change = ((context->pending_preedit.text == NULL)
                 != (context->current_preedit.text == NULL));

  if (state_change && !context->current_preedit.text)
    g_signal_emit_by_name (context, "preedit-start");

  g_free (context->current_preedit.text);
  g_clear_pointer (&context->current_preedit.style_hints, g_array_unref);
  context->current_preedit = context->pending_preedit;
  context->pending_preedit = defaults;

  g_signal_emit_by_name (context, "preedit-changed");

  if (state_change && !context->current_preedit.text)
    g_signal_emit_by_name (context, "preedit-end");
}

static void
text_input_commit (void                     *data,
                   struct zwp_text_input_v3 *text_input,
                   const char               *text)
{
  GtkIMContextWaylandGlobal *global = data;
  GtkIMContextWayland *context;

  if (!global->current)
      return;

  context = GTK_IM_CONTEXT_WAYLAND (global->current);

  g_free (context->pending_commit);
  context->pending_commit = g_strdup (text);
}

static void
text_input_commit_apply (GtkIMContextWaylandGlobal *global)
{
  GtkIMContextWayland *context;

  context = GTK_IM_CONTEXT_WAYLAND (global->current);
  if (context->pending_commit)
    g_signal_emit_by_name (global->current, "commit", context->pending_commit);
  g_clear_pointer (&context->pending_commit, g_free);
}

static void
text_input_delete_surrounding_text (void                     *data,
                                    struct zwp_text_input_v3 *text_input,
                                    uint32_t                  before_length,
                                    uint32_t                  after_length)
{
  GtkIMContextWaylandGlobal *global = data;
  GtkIMContextWayland *context;
  char *cursor_pointer;
  uint32_t char_before_length;
  uint32_t char_after_length;

  if (!global->current)
      return;

  context = GTK_IM_CONTEXT_WAYLAND (global->current);

  /* We already got byte lengths from text_input_v3, but GTK uses char lengths
   * for delete_surrounding, So convert it here.
   */
  cursor_pointer = context->surrounding.text + context->surrounding.cursor_idx;
  char_before_length = g_utf8_pointer_to_offset (cursor_pointer - before_length, cursor_pointer);
  char_after_length = g_utf8_pointer_to_offset (cursor_pointer, cursor_pointer + after_length);

  context->pending_surrounding_delete.before_length = char_before_length;
  context->pending_surrounding_delete.after_length = char_after_length;
}

static void
text_input_delete_surrounding_text_apply (GtkIMContextWaylandGlobal *global)
{
  GtkIMContextWayland *context;
  gboolean retval;
  int len;
  struct surrounding_delete defaults = {0};

  context = GTK_IM_CONTEXT_WAYLAND (global->current);

  len = context->pending_surrounding_delete.after_length
      + context->pending_surrounding_delete.before_length;
  if (len > 0)
    {
      g_signal_emit_by_name (global->current, "delete-surrounding",
                             -context->pending_surrounding_delete.before_length,
                             len, &retval);
      notify_im_change (GTK_IM_CONTEXT_WAYLAND (context),
                        ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_INPUT_METHOD);
    }

  context->pending_surrounding_delete = defaults;
}

static void
text_input_done (void                     *data,
                 struct zwp_text_input_v3 *text_input,
                 uint32_t                  serial)
{
  GtkIMContextWaylandGlobal *global = data;
  GtkIMContextWayland *context;
  gboolean update_im;

  global->done_serial = serial;

  if (!global->current)
    return;

  context = GTK_IM_CONTEXT_WAYLAND (global->current);
  update_im = (context->pending_commit != NULL ||
               g_strcmp0 (context->pending_preedit.text,
                          context->current_preedit.text) != 0);

  text_input_delete_surrounding_text_apply (global);
  text_input_commit_apply (global);
  text_input_preedit_apply (global);

  if (update_im && global->serial == serial)
    notify_im_change (context, ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_INPUT_METHOD);
}

static void
notify_surrounding_text (GtkIMContextWayland *context)
{
#define MAX_LEN 4000
  GtkIMContextWaylandGlobal *global;
  const char *start, *end;
  int len, cursor, anchor;
  char *str = NULL;

  if (!context->surrounding.text)
    return;
  global = gtk_im_context_wayland_get_global (context);
  if (global == NULL)
    return;

  len = strlen (context->surrounding.text);
  cursor = context->surrounding.cursor_idx;
  anchor = context->surrounding.anchor_idx;

  /* The protocol specifies a maximum length of 4KiB on transfers,
   * mangle the surrounding text if it's bigger than that, and relocate
   * cursor/anchor locations as per the string being sent.
   */
  if (len > MAX_LEN)
    {
      if (context->surrounding.cursor_idx < MAX_LEN &&
          context->surrounding.anchor_idx < MAX_LEN)
        {
          start = context->surrounding.text;
          end = &context->surrounding.text[MAX_LEN];
        }
      else if (context->surrounding.cursor_idx > len - MAX_LEN &&
               context->surrounding.anchor_idx > len - MAX_LEN)
        {
          start = &context->surrounding.text[len - MAX_LEN];
          end = &context->surrounding.text[len];
        }
      else
        {
          int mid, a, b;
          int cursor_len = ABS (context->surrounding.cursor_idx -
                                context->surrounding.anchor_idx);

          if (cursor_len > MAX_LEN)
            {
              g_warn_if_reached ();
              return;
            }

          mid = MIN (context->surrounding.cursor_idx,
                     context->surrounding.anchor_idx) + (cursor_len / 2);
          a = MAX (0, mid - (MAX_LEN / 2));
          b = MIN (len, mid + (MAX_LEN / 2));

          start = &context->surrounding.text[a];
          end = &context->surrounding.text[b];
        }

      if (start != context->surrounding.text)
        start = g_utf8_next_char (start);
      if (end != &context->surrounding.text[len])
        end = g_utf8_find_prev_char (context->surrounding.text, end);

      cursor -= start - context->surrounding.text;
      anchor -= start - context->surrounding.text;

      str = g_strndup (start, end - start);
    }

  zwp_text_input_v3_set_surrounding_text (global->text_input,
                                          str ? str : context->surrounding.text,
                                          cursor, anchor);
  zwp_text_input_v3_set_text_change_cause (global->text_input,
                                           context->surrounding_change);
  g_free (str);
#undef MAX_LEN
}

static void
notify_cursor_location (GtkIMContextWayland *context)
{
  GtkIMContextWaylandGlobal *global;
  cairo_rectangle_int_t rect;

  global = gtk_im_context_wayland_get_global (context);
  if (global == NULL)
    return;

  rect = context->surface_cursor_rect;
  zwp_text_input_v3_set_cursor_rectangle (global->text_input,
                                          rect.x, rect.y,
                                          rect.width, rect.height);
}

static uint32_t
translate_hints (GtkIMContextWayland *context,
                 GtkInputHints        input_hints,
                 GtkInputPurpose      purpose)
{
  GtkIMContextWaylandGlobal *global;
  uint32_t hints = 0;

  if (input_hints & GTK_INPUT_HINT_SPELLCHECK)
    hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_SPELLCHECK;
  if (input_hints & GTK_INPUT_HINT_WORD_COMPLETION)
    hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_COMPLETION;
  if (input_hints & GTK_INPUT_HINT_LOWERCASE)
    hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_LOWERCASE;
  if (input_hints & GTK_INPUT_HINT_UPPERCASE_CHARS)
    hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_UPPERCASE;
  if (input_hints & GTK_INPUT_HINT_UPPERCASE_WORDS)
    hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_TITLECASE;
  if (input_hints & GTK_INPUT_HINT_UPPERCASE_SENTENCES)
    hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_AUTO_CAPITALIZATION;

  global = gtk_im_context_wayland_get_global (context);

  if (zwp_text_input_v3_get_version (global->text_input) >=
      ZWP_TEXT_INPUT_V3_CONTENT_HINT_NO_EMOJI_SINCE_VERSION)
    {
      if (input_hints & GTK_INPUT_HINT_NO_EMOJI)
        hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_NO_EMOJI;
    }

  if (zwp_text_input_v3_get_version (global->text_input) >=
      ZWP_TEXT_INPUT_V3_CONTENT_HINT_ON_SCREEN_INPUT_PROVIDED_SINCE_VERSION)
    {
      if (input_hints & GTK_INPUT_HINT_INHIBIT_OSK)
        hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_ON_SCREEN_INPUT_PROVIDED;
    }

  if (zwp_text_input_v3_get_version (global->text_input) >=
      ZWP_TEXT_INPUT_V3_CONTENT_HINT_PREEDIT_SHOWN_SINCE_VERSION)
    {
      if (context->use_preedit)
        hints |= ZWP_TEXT_INPUT_V3_CONTENT_HINT_PREEDIT_SHOWN;
    }

  if (purpose == GTK_INPUT_PURPOSE_PIN ||
      purpose == GTK_INPUT_PURPOSE_PASSWORD)
    {
      hints |= (ZWP_TEXT_INPUT_V3_CONTENT_HINT_HIDDEN_TEXT |
                ZWP_TEXT_INPUT_V3_CONTENT_HINT_SENSITIVE_DATA);
    }

  return hints;
}

static uint32_t
translate_purpose (GtkInputPurpose purpose)
{
  switch (purpose)
    {
    case GTK_INPUT_PURPOSE_FREE_FORM:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NORMAL;
    case GTK_INPUT_PURPOSE_ALPHA:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_ALPHA;
    case GTK_INPUT_PURPOSE_DIGITS:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_DIGITS;
    case GTK_INPUT_PURPOSE_NUMBER:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NUMBER;
    case GTK_INPUT_PURPOSE_PHONE:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_PHONE;
    case GTK_INPUT_PURPOSE_URL:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_URL;
    case GTK_INPUT_PURPOSE_EMAIL:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_EMAIL;
    case GTK_INPUT_PURPOSE_NAME:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NAME;
    case GTK_INPUT_PURPOSE_PASSWORD:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_PASSWORD;
    case GTK_INPUT_PURPOSE_PIN:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_PIN;
    case GTK_INPUT_PURPOSE_TERMINAL:
      return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_TERMINAL;
    default:
      g_assert_not_reached ();
    }

  return ZWP_TEXT_INPUT_V3_CONTENT_PURPOSE_NORMAL;
}

static void
notify_content_type (GtkIMContextWayland *context)
{
  GtkIMContextWaylandGlobal *global;
  GtkInputHints hints;
  GtkInputPurpose purpose;

  global = gtk_im_context_wayland_get_global (context);
  if (global == NULL)
    return;

  g_object_get (context,
                "input-hints", &hints,
                "input-purpose", &purpose,
                NULL);

  zwp_text_input_v3_set_content_type (global->text_input,
                                      translate_hints (context, hints, purpose),
                                      translate_purpose (purpose));
}

static void
commit_state (GtkIMContextWayland *context)
{
  GtkIMContextWaylandGlobal *global;

  global = gtk_im_context_wayland_get_global (context);
  if (global == NULL)
    return;

  global->serial++;
  zwp_text_input_v3_commit (global->text_input);
  context->surrounding_change = ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_INPUT_METHOD;
}

static void
gtk_im_context_wayland_finalize (GObject *object)
{
  GtkIMContextWayland *context = GTK_IM_CONTEXT_WAYLAND (object);

  gtk_im_context_wayland_focus_out (GTK_IM_CONTEXT (context));
  gtk_im_context_set_client_widget (GTK_IM_CONTEXT (context), NULL);

  g_free (context->surrounding.text);
  g_free (context->current_preedit.text);
  g_clear_pointer (&context->current_preedit.style_hints, g_array_unref);
  g_free (context->pending_preedit.text);
  g_clear_pointer (&context->pending_preedit.style_hints, g_array_unref);
  g_free (context->pending_commit);

  g_clear_pointer (&context->style_css_nodes, g_hash_table_unref);

  G_OBJECT_CLASS (gtk_im_context_wayland_parent_class)->finalize (object);
}

static void
update_css_node_state (gpointer key,
                       gpointer value,
                       gpointer user_data)
{
  GtkCssNode *css_node = value;
  GtkStateFlags state_flags = GPOINTER_TO_UINT (user_data);

  gtk_css_node_set_state (css_node, state_flags & ~GTK_STATE_FLAG_DROP_ACTIVE);
}

static void
on_widget_state_changed (GtkWidget            *widget,
                         GtkStateFlags         flags,
                         GtkIMContextWayland  *context)
{
  g_hash_table_foreach (context->style_css_nodes,
                        update_css_node_state, GUINT_TO_POINTER (flags));
}

static void
after_layout_cb (GtkIMContext *context)
{
  GtkIMContextWayland *context_wayland = GTK_IM_CONTEXT_WAYLAND (context);
  cairo_rectangle_int_t rect;
  GtkNative *native;
  graphene_point_t p;
  double nx, ny;

  native = gtk_widget_get_native (context_wayland->widget);
  if (!native)
    return;

  /* Compute surface-local coordinates */
  rect = context_wayland->cursor_rect;

  if (!gtk_widget_compute_point (context_wayland->widget,
                                 GTK_WIDGET (native),
                                 &GRAPHENE_POINT_INIT (rect.x, rect.y),
                                 &p))
    graphene_point_init (&p, rect.x, rect.y);

  gtk_native_get_surface_transform (native, &nx, &ny);
  rect.x = p.x + nx;
  rect.y = p.y + ny;

  if (context_wayland->surface_cursor_rect.x != rect.x ||
      context_wayland->surface_cursor_rect.y != rect.y ||
      context_wayland->surface_cursor_rect.width != rect.width ||
      context_wayland->surface_cursor_rect.height != rect.height)
    {
      context_wayland->surface_cursor_rect = rect;

      notify_cursor_location (context_wayland);
      commit_state (context_wayland);
    }
}

static void
on_widget_realize (GtkWidget           *widget,
                   GtkIMContextWayland *context)
{
  GdkFrameClock *frame_clock;

  frame_clock = gtk_widget_get_frame_clock (widget);
  if (frame_clock)
    {
      context->after_layout_id =
        g_signal_connect_object (frame_clock, "layout",
                                 G_CALLBACK (after_layout_cb), context,
                                 G_CONNECT_AFTER | G_CONNECT_SWAPPED);
    }
}

static void
on_widget_unrealize (GtkWidget           *widget,
                     GtkIMContextWayland *context)
{
  GdkFrameClock *frame_clock;

  frame_clock = gtk_widget_get_frame_clock (context->widget);
  g_clear_signal_handler (&context->after_layout_id, frame_clock);
}

static void
gtk_im_context_wayland_set_client_widget (GtkIMContext *context,
                                          GtkWidget    *widget)
{
  GtkIMContextWayland *context_wayland = GTK_IM_CONTEXT_WAYLAND (context);

  if (widget == context_wayland->widget)
    return;

  if (context_wayland->widget)
    {
      g_hash_table_remove_all (context_wayland->style_css_nodes);
      on_widget_unrealize (widget, context_wayland);
      g_signal_handlers_disconnect_by_func (context_wayland->widget,
                                            on_widget_state_changed,
                                            context);
      g_signal_handlers_disconnect_by_func (context_wayland->widget,
                                            on_widget_realize,
                                            context);
      g_signal_handlers_disconnect_by_func (context_wayland->widget,
                                            on_widget_unrealize,
                                            context);
      gtk_im_context_wayland_focus_out (context);

      g_clear_weak_pointer (&context_wayland->widget);
    }

  context_wayland->widget = widget;

  if (context_wayland->widget)
    {
      g_object_add_weak_pointer (G_OBJECT (context_wayland->widget),
                                 (gpointer*) &context_wayland->widget);

      g_signal_connect (context_wayland->widget, "state-flags-changed",
                        G_CALLBACK (on_widget_state_changed), context);
      g_signal_connect (context_wayland->widget, "realize",
                        G_CALLBACK (on_widget_realize), context);
      g_signal_connect (context_wayland->widget, "unrealize",
                        G_CALLBACK (on_widget_unrealize), context);
      on_widget_realize (widget, context_wayland);
    }
}

static void
on_css_node_style_changed (GtkCssNode          *node,
                           GtkCssStyleChange   *change,
                           GtkIMContextWayland *context)
{
  if (!context->widget)
    return;

  if (gtk_css_style_change_affects (change, GTK_CSS_AFFECTS_SIZE))
    gtk_widget_queue_resize (context->widget);
  else
    gtk_widget_queue_draw (context->widget);
}

static GtkCssNode *
lookup_css_node (GtkIMContextWayland *context_wayland,
                 unsigned int         hint_flags)
{
  GtkCssNode *css_node, *parent_node;

  css_node = g_hash_table_lookup (context_wayland->style_css_nodes,
                                  GUINT_TO_POINTER (hint_flags));

  if (!css_node)
    {

      parent_node = gtk_im_context_get_parent_node (GTK_IM_CONTEXT (context_wayland));
      if (!parent_node)
        parent_node = gtk_widget_get_css_node (context_wayland->widget);

      if (!parent_node)
        return NULL;

      css_node = gtk_css_node_new ();
      gtk_css_node_set_name (css_node, g_quark_from_static_string ("preedit"));
      gtk_css_node_set_parent (css_node, parent_node);
      gtk_css_node_set_state (css_node, gtk_css_node_get_state (parent_node));

      if ((hint_flags & (1 << ZWP_TEXT_INPUT_V3_PREEDIT_HINT_WHOLE)) != 0)
        gtk_css_node_add_class (css_node, g_quark_from_static_string ("whole"));
      if ((hint_flags & (1 << ZWP_TEXT_INPUT_V3_PREEDIT_HINT_SELECTION)) != 0)
        gtk_css_node_add_class (css_node, g_quark_from_static_string ("selection"));
      if ((hint_flags & (1 << ZWP_TEXT_INPUT_V3_PREEDIT_HINT_PREDICTION)) != 0)
        gtk_css_node_add_class (css_node, g_quark_from_static_string ("prediction"));
      if ((hint_flags & (1 << ZWP_TEXT_INPUT_V3_PREEDIT_HINT_PREFIX)) != 0)
        gtk_css_node_add_class (css_node, g_quark_from_static_string ("prefix"));
      if ((hint_flags & (1 << ZWP_TEXT_INPUT_V3_PREEDIT_HINT_SUFFIX)) != 0)
        gtk_css_node_add_class (css_node, g_quark_from_static_string ("suffix"));
      if ((hint_flags & (1 << ZWP_TEXT_INPUT_V3_PREEDIT_HINT_SPELLING_ERROR)) != 0)
        gtk_css_node_add_class (css_node, g_quark_from_static_string ("spelling-error"));
      if ((hint_flags & (1 << ZWP_TEXT_INPUT_V3_PREEDIT_HINT_COMPOSE_ERROR)) != 0)
        gtk_css_node_add_class (css_node, g_quark_from_static_string ("compose-error"));

      g_signal_connect (css_node, "style-changed",
                        G_CALLBACK (on_css_node_style_changed),
                        context_wayland);

      g_hash_table_insert (context_wayland->style_css_nodes, GUINT_TO_POINTER (hint_flags), css_node);
    }

  return css_node;
}

static void
node_to_pango_attrs (GtkIMContextWayland        *context_wayland,
                     GtkIMContextPreeditSegment *segment,
                     GtkCssNode                 *node,
                     PangoAttrList              *attrs)
{
  PangoAttrList *node_attrs;
  PangoAttribute *attr;
  GtkCssStyle *style;
  const GdkRGBA *color;

  node_attrs = gtk_css_style_get_pango_attributes (gtk_css_node_get_style (node));
  if (node_attrs)
    {
      GSList *attr_list, *l;

      attr_list = pango_attr_list_get_attributes (node_attrs);

      /* Change start/end indexes and move to the overall list */
      for (l = attr_list; l; l = l->next)
        {
          attr = l->data;
          attr->start_index = segment->start_idx;
          attr->end_index = segment->end_idx;
          pango_attr_list_insert (attrs, attr);
        }

      pango_attr_list_unref (node_attrs);
      g_slist_free (attr_list);
    }

  style = gtk_css_node_get_style (node);

  /* Foreground */
  color = gtk_css_color_value_get_rgba (style->used->color);

  if (color->alpha > 0)
    {
      attr = pango_attr_foreground_new (CLAMP (color->red * 65535. + 0.5, 0, 65535),
                                        CLAMP (color->green * 65535. + 0.5, 0, 65535),
                                        CLAMP (color->blue * 65535. + 0.5, 0, 65535));
      attr->start_index = segment->start_idx;
      attr->end_index = segment->end_idx;
      pango_attr_list_insert (attrs, attr);

      if (color->alpha < 1)
        {
          attr = pango_attr_foreground_alpha_new (CLAMP (color->alpha * 65535. + 0.5, 0, 65535));
          attr->start_index = segment->start_idx;
          attr->end_index = segment->end_idx;
          pango_attr_list_insert (attrs, attr);
        }
    }

  /* Background */
  color = gtk_css_color_value_get_rgba (style->used->background_color);

  if (color->alpha > 0)
    {
      attr = pango_attr_background_new (CLAMP (color->red * 65535. + 0.5, 0, 65535),
                                        CLAMP (color->green * 65535. + 0.5, 0, 65535),
                                        CLAMP (color->blue * 65535. + 0.5, 0, 65535));
      attr->start_index = segment->start_idx;
      attr->end_index = segment->end_idx;
      pango_attr_list_insert (attrs, attr);

      if (color->alpha < 1)
        {
          attr = pango_attr_background_alpha_new (CLAMP (color->alpha * 65535. + 0.5, 0, 65535));
          attr->start_index = segment->start_idx;
          attr->end_index = segment->end_idx;
          pango_attr_list_insert (attrs, attr);
        }
    }
}

static PangoAttrList *
convert_style_hints_to_pango (GtkIMContextWayland *context_wayland,
                              const char          *text)
{
  PangoAttrList *attrs;
  PangoAttribute *attr;
  unsigned int i;

  attrs = pango_attr_list_new ();

  /* enable fallback, since IBus will send us things like ⎄ */
  attr = pango_attr_fallback_new (TRUE);
  attr->start_index = 0;
  attr->end_index = strlen (text);
  pango_attr_list_insert (attrs, attr);

  if (!context_wayland->current_preedit.style_hints)
    {
      /* Add default underline when there are no style hints from the compositor.
       * This handles cases where the compositor doesn't support preedit hints
       * (e.g., older protocol versions)
       */
      if (strlen (text) > 0)
        {
          attr = pango_attr_underline_new (PANGO_UNDERLINE_SINGLE);
          attr->start_index = 0;
          attr->end_index = strlen (text);
          pango_attr_list_insert (attrs, attr);
        }
      return attrs;
    }

  for (i = 0; i < context_wayland->current_preedit.style_hints->len; i++)
    {
      GtkIMContextPreeditSegment *segment;
      GtkCssNode *node;

      segment = &g_array_index (context_wayland->current_preedit.style_hints,
                                GtkIMContextPreeditSegment, i);
      node = lookup_css_node (context_wayland, segment->hint_flags);

      if (node)
        node_to_pango_attrs (context_wayland, segment, node, attrs);
    }

  return attrs;
}

static void
gtk_im_context_wayland_get_preedit_string (GtkIMContext   *context,
                                           char          **str,
                                           PangoAttrList **attrs,
                                           int            *cursor_pos)
{
  GtkIMContextWayland *context_wayland = GTK_IM_CONTEXT_WAYLAND (context);
  const char *preedit_str;

  preedit_str =
    context_wayland->current_preedit.text ? context_wayland->current_preedit.text : "";

  if (cursor_pos)
    *cursor_pos = g_utf8_strlen (preedit_str,
                                 context_wayland->current_preedit.cursor_begin);

  if (str)
    *str = g_strdup (preedit_str);

  if (attrs)
    *attrs = convert_style_hints_to_pango (context_wayland, preedit_str);
}

static void
gtk_im_context_commit_char (GtkIMContext *context,
                            gunichar      ch)
{
  char buf[8] = { 0, };

  g_unichar_to_utf8 (ch, buf);

  g_signal_emit_by_name (context, "commit", buf);
}

static gboolean
gtk_im_context_wayland_filter_keypress (GtkIMContext *context,
                                        GdkEvent     *event)
{
  guint keyval, state;
  gunichar ch;
  GdkModifierType no_text_input_mask = GDK_ALT_MASK|GDK_CONTROL_MASK|GDK_SUPER_MASK|GDK_HYPER_MASK;

  if (gdk_event_get_event_type (event) == GDK_KEY_RELEASE)
    return FALSE;

  keyval = gdk_key_event_get_keyval (event);
  state = gdk_event_get_modifier_state (event);

  if (state & no_text_input_mask)
    return FALSE;

  ch = gdk_keyval_to_unicode (keyval);
  if (ch != 0 && !g_unichar_iscntrl (ch))
    {
      gtk_im_context_commit_char (context, ch);
      return TRUE;
    }

  return FALSE;
}

static void
enable (GtkIMContextWayland       *context_wayland,
        GtkIMContextWaylandGlobal *global)
{
  zwp_text_input_v3_enable (global->text_input);

  notify_im_change (context_wayland,
                    ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_OTHER);
}

static void
disable (GtkIMContextWayland       *context_wayland,
         GtkIMContextWaylandGlobal *global)
{
  zwp_text_input_v3_disable (global->text_input);
  commit_state (context_wayland);

  /* The commit above will still count in the .done event accounting,
   * we should account for it, lest the serial gets out of sync after
   * a future focus_in/enable.
   */
  global->done_serial++;

  /* after disable, incoming state changes won't take effect anyway */
  if (context_wayland->current_preedit.text)
    {
      text_input_preedit (global, global->text_input, NULL, 0, 0);
      text_input_preedit_apply (global);
    }
}

static void
text_input_enter (void                     *data,
                  struct zwp_text_input_v3 *text_input,
                  struct wl_surface        *surface)
{
  GtkIMContextWaylandGlobal *global = data;

  global->focused = TRUE;

  if (global->current)
    enable (GTK_IM_CONTEXT_WAYLAND (global->current), global);
}

static void
text_input_leave (void                     *data,
                  struct zwp_text_input_v3 *text_input,
                  struct wl_surface        *surface)
{
  GtkIMContextWaylandGlobal *global = data;

  global->focused = FALSE;

  if (global->current)
    disable (GTK_IM_CONTEXT_WAYLAND (global->current), global);
}

static void
text_input_action (void                     *data,
		   struct zwp_text_input_v3 *text_input,
		   uint32_t                  action,
		   uint32_t                  serial)
{
  GtkIMContextWaylandGlobal *global = data;
  GtkIMContextWayland *context = GTK_IM_CONTEXT_WAYLAND (global->current);

  if (context)
    context->pending_action = action;
}

static void
text_input_language (void                     *data,
                     struct zwp_text_input_v3 *text_input,
                     const char               *lang)
{
}

static void
text_input_preedit_hint (void                                *data,
                         struct zwp_text_input_v3            *text_input,
                         uint32_t                             begin,
                         uint32_t                             end,
                         enum zwp_text_input_v3_preedit_hint  hint)
{
  GtkIMContextWaylandGlobal *global = data;
  GtkIMContextWayland *context = GTK_IM_CONTEXT_WAYLAND (global->current);
  GtkIMContextPreeditSegment *segment, new_segment;
  int start_idx, end_idx;
  int first_start_idx = G_MAXINT, last_end_idx = -1;
  unsigned int i;

  g_return_if_fail (begin < G_MAXUINT16);
  g_return_if_fail (end < G_MAXUINT16);
  start_idx = (int)begin;
  end_idx = (int)end;

  if (!context->pending_preedit.style_hints)
    {
      context->pending_preedit.style_hints =
        g_array_new (FALSE, FALSE, sizeof (GtkIMContextPreeditSegment));
    }

  /* Convert to a list of non-overlapping segments */
  for (i = 0; i < context->pending_preedit.style_hints->len; i++)
    {
      int increment = 0;
      segment = &g_array_index (context->pending_preedit.style_hints,
                                GtkIMContextPreeditSegment, i);

      /* This segment is unaffected by the new hint */
      if (start_idx >= segment->end_idx || end_idx < segment->start_idx)
        continue;

      if (start_idx <= segment->start_idx && end_idx >= segment->end_idx)
        {
          /* Segment is affected as a whole */
          segment->hint_flags |= (1 << hint);
        }
      else
        {
          unsigned int hint_flags;

          hint_flags = segment->hint_flags;
          segment->hint_flags |= (1 << hint);

          if (end_idx < segment->end_idx)
            {
              /* Partition at the end */
              new_segment.start_idx = end_idx;
              new_segment.end_idx = segment->end_idx;
              new_segment.hint_flags = hint_flags;
              segment->end_idx = end_idx;
              g_array_insert_val (context->pending_preedit.style_hints, i + 1, new_segment);
              segment = &g_array_index (context->pending_preedit.style_hints,
                                        GtkIMContextPreeditSegment, i);
              ++increment;
            }

          if (start_idx > segment->start_idx)
            {
              /* Partition at the beginning */
              new_segment.start_idx = segment->start_idx;
              new_segment.end_idx = start_idx;
              new_segment.hint_flags = hint_flags;
              segment->start_idx = start_idx;
              g_array_insert_val (context->pending_preedit.style_hints, i, new_segment);
              segment = &g_array_index (context->pending_preedit.style_hints,
                                        GtkIMContextPreeditSegment, i);
              ++increment;
            }
            i += increment;
        }

      first_start_idx = MIN (segment->start_idx, first_start_idx);
      last_end_idx = segment->end_idx;
    }

  /* Prepend any missing segment */
  if (start_idx < first_start_idx)
    {
      new_segment.start_idx = start_idx;
      new_segment.end_idx = MIN(end_idx, first_start_idx);
      new_segment.hint_flags = (1 << hint);
      g_array_prepend_val (context->pending_preedit.style_hints, new_segment);
      last_end_idx = MAX (last_end_idx, end_idx);
    }

  /* Append any missing segment */
  if (last_end_idx >= 0 && end_idx > last_end_idx)
    {
      new_segment.start_idx = MAX(start_idx, last_end_idx);
      new_segment.end_idx = end_idx;
      new_segment.hint_flags = (1 << hint);
      g_array_append_val (context->pending_preedit.style_hints, new_segment);
    }
}

static const struct zwp_text_input_v3_listener text_input_listener = {
  text_input_enter,
  text_input_leave,
  text_input_preedit,
  text_input_commit,
  text_input_delete_surrounding_text,
  text_input_done,
  text_input_action,
  text_input_language,
  text_input_preedit_hint,
};

static void
registry_handle_global (void               *data,
                        struct wl_registry *registry,
                        uint32_t            id,
                        const char         *interface,
                        uint32_t            version)
{
  GtkIMContextWaylandGlobal *global = data;
  GdkSeat *seat = gdk_display_get_default_seat (global->gdk_display);

  if (strcmp (interface, "zwp_text_input_manager_v3") == 0)
    {
      global->text_input_manager_wl_id = id;
      global->text_input_manager =
        wl_registry_bind (global->registry, global->text_input_manager_wl_id,
                          &zwp_text_input_manager_v3_interface,
                          MIN (version, TEXT_INPUT_SUPPORTED_PROTOCOL_VERSION));
      global->text_input =
        zwp_text_input_manager_v3_get_text_input (global->text_input_manager,
                                                  gdk_wayland_seat_get_wl_seat (seat));
      global->serial = 0;
      zwp_text_input_v3_add_listener (global->text_input,
                                      &text_input_listener, global);
    }
#ifdef WL_FIXES_ACK_GLOBAL_REMOVE
  else if (strcmp (interface, "wl_fixes") == 0)
    {
      global->fixes =
        wl_registry_bind (global->registry, id, &wl_fixes_interface,
                          MIN (version, WL_FIXES_ACK_GLOBAL_REMOVE_SINCE_VERSION));
    }
#endif
}

static void
registry_handle_global_remove (void               *data,
                               struct wl_registry *registry,
                               uint32_t            id)
{
  GtkIMContextWaylandGlobal *global = data;

  if (id == global->text_input_manager_wl_id)
  {
    g_clear_pointer (&global->text_input, zwp_text_input_v3_destroy);
    g_clear_pointer (&global->text_input_manager, zwp_text_input_manager_v3_destroy);
  }

#ifdef WL_FIXES_ACK_GLOBAL_REMOVE
  if (global->fixes && wl_fixes_get_version (global->fixes) >= WL_FIXES_ACK_GLOBAL_REMOVE_SINCE_VERSION)
    wl_fixes_ack_global_remove (global->fixes, registry, id);
#endif
}

static const struct wl_registry_listener registry_listener = {
    registry_handle_global,
    registry_handle_global_remove
};

static void
gtk_im_context_wayland_global_free (gpointer data)
{
  GtkIMContextWaylandGlobal *global = data;

  g_free (global);
}

GtkIMContextWaylandGlobal *
gtk_im_context_wayland_global_get (GdkDisplay *display)
{
  GtkIMContextWaylandGlobal *global;

  global = g_object_get_data (G_OBJECT (display), "gtk-im-context-wayland-global");
  if (global != NULL)
    return global;

  global = g_new0 (GtkIMContextWaylandGlobal, 1);
  global->gdk_display = display;
  global->display = gdk_wayland_display_get_wl_display (display);
  global->registry = wl_display_get_registry (global->display);

  wl_registry_add_listener (global->registry, &registry_listener, global);

  g_object_set_data_full (G_OBJECT (display),
                          "gtk-im-context-wayland-global",
                          global,
                          gtk_im_context_wayland_global_free);

  return global;
}

static void
gtk_im_context_wayland_focus_in (GtkIMContext *context)
{
  GtkIMContextWayland *self = GTK_IM_CONTEXT_WAYLAND (context);
  GtkIMContextWaylandGlobal *global;

  if (self->widget == NULL)
    return;

  global = gtk_im_context_wayland_global_get (gtk_widget_get_display (self->widget));
  if (global->current == context)
    return;

  global->current = context;
  if (!global->text_input)
    return;

  if (global->focused)
    enable (self, global);
}

static void
gtk_im_context_wayland_focus_out (GtkIMContext *context)
{
  GtkIMContextWayland *self = GTK_IM_CONTEXT_WAYLAND (context);
  GtkIMContextWaylandGlobal *global;

  global = gtk_im_context_wayland_get_global (self);
  if (global == NULL)
    return;

  if (global->focused)
    disable (self, global);

  global->current = NULL;
}

static void
gtk_im_context_wayland_reset (GtkIMContext *context)
{
  notify_im_change (GTK_IM_CONTEXT_WAYLAND (context),
                    ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_OTHER);
}

static void
gtk_im_context_wayland_set_cursor_location (GtkIMContext *context,
                                            GdkRectangle *cursor_rect)
{
  GtkIMContextWayland *context_wayland;
  GdkFrameClock *frame_clock = NULL;

  context_wayland = GTK_IM_CONTEXT_WAYLAND (context);

  if (context_wayland->cursor_rect.x == cursor_rect->x &&
      context_wayland->cursor_rect.y == cursor_rect->y &&
      context_wayland->cursor_rect.width == cursor_rect->width &&
      context_wayland->cursor_rect.height == cursor_rect->height)
    return;

  context_wayland->cursor_rect = *cursor_rect;

  if (context_wayland->widget)
    frame_clock = gtk_widget_get_frame_clock (context_wayland->widget);

  if (frame_clock)
    gdk_frame_clock_request_phase (frame_clock, GDK_FRAME_CLOCK_PHASE_LAYOUT);
}

static void
gtk_im_context_wayland_set_use_preedit (GtkIMContext *context,
                                        gboolean      use_preedit)
{
  GtkIMContextWayland *context_wayland = GTK_IM_CONTEXT_WAYLAND (context);

  context_wayland->use_preedit = !!use_preedit;
}

static void
gtk_im_context_wayland_set_surrounding (GtkIMContext *context,
                                        const char   *text,
                                        int           len,
                                        int           cursor_index,
                                        int           selection_bound)
{
  GtkIMContextWayland *context_wayland;

  context_wayland = GTK_IM_CONTEXT_WAYLAND (context);

  if (context_wayland->surrounding.text && text &&
      (len < 0 || len == strlen (context_wayland->surrounding.text)) &&
      strncmp (context_wayland->surrounding.text, text, len) == 0 &&
      context_wayland->surrounding.cursor_idx == cursor_index &&
      context_wayland->surrounding.anchor_idx == selection_bound)
    return;

  g_free (context_wayland->surrounding.text);
  context_wayland->surrounding.text = g_strndup (text, len);
  context_wayland->surrounding.cursor_idx = cursor_index;
  context_wayland->surrounding.anchor_idx = selection_bound;
}

static gboolean
gtk_im_context_wayland_get_surrounding (GtkIMContext  *context,
                                        char         **text,
                                        int           *cursor_index,
                                        int           *selection_bound)
{
  GtkIMContextWayland *context_wayland;

  context_wayland = GTK_IM_CONTEXT_WAYLAND (context);

  if (!context_wayland->surrounding.text)
    return FALSE;

  *text = context_wayland->surrounding.text;
  *cursor_index = context_wayland->surrounding.cursor_idx;
  *selection_bound = context_wayland->surrounding.anchor_idx;
  return TRUE;
}

static void
gtk_im_context_wayland_commit (GtkIMContext *context,
                               const gchar  *str)
{
  notify_im_change (GTK_IM_CONTEXT_WAYLAND (context),
                    ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_INPUT_METHOD);
}

static gboolean
gtk_im_context_wayland_activate_osk_with_event (GtkIMContext *context,
                                                GdkEvent     *event)
{
  GtkIMContextWaylandGlobal *global;

  global = gtk_im_context_wayland_get_global (GTK_IM_CONTEXT_WAYLAND (context));
  if (global == NULL)
    return FALSE;

  if (zwp_text_input_v3_get_version (global->text_input) >=
      ZWP_TEXT_INPUT_V3_SHOW_INPUT_PANEL_SINCE_VERSION)
    zwp_text_input_v3_show_input_panel (global->text_input);
  else
    {
      zwp_text_input_v3_enable (global->text_input);
      notify_im_change (GTK_IM_CONTEXT_WAYLAND (context),
                        ZWP_TEXT_INPUT_V3_CHANGE_CAUSE_OTHER);
    }

  return TRUE;
}

static void
gtk_im_context_wayland_class_init (GtkIMContextWaylandClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GtkIMContextClass *im_context_class = GTK_IM_CONTEXT_CLASS (klass);

  object_class->finalize = gtk_im_context_wayland_finalize;

  im_context_class->set_client_widget = gtk_im_context_wayland_set_client_widget;
  im_context_class->get_preedit_string = gtk_im_context_wayland_get_preedit_string;
  im_context_class->filter_keypress = gtk_im_context_wayland_filter_keypress;
  im_context_class->focus_in = gtk_im_context_wayland_focus_in;
  im_context_class->focus_out = gtk_im_context_wayland_focus_out;
  im_context_class->reset = gtk_im_context_wayland_reset;
  im_context_class->set_cursor_location = gtk_im_context_wayland_set_cursor_location;
  im_context_class->set_use_preedit = gtk_im_context_wayland_set_use_preedit;
  im_context_class->set_surrounding_with_selection = gtk_im_context_wayland_set_surrounding;
  im_context_class->get_surrounding_with_selection = gtk_im_context_wayland_get_surrounding;
  im_context_class->commit = gtk_im_context_wayland_commit;
  im_context_class->activate_osk_with_event = gtk_im_context_wayland_activate_osk_with_event;
}

static void
on_content_type_changed (GtkIMContextWayland *context)
{
  notify_content_type (context);
  commit_state (context);
}

static void
unset_css_node (GtkCssNode *node)
{
  gtk_css_node_set_parent (node, NULL);
  g_object_unref (node);
}

static void
gtk_im_context_wayland_init (GtkIMContextWayland *context)
{
  context->use_preedit = TRUE;
  g_signal_connect_swapped (context, "notify::input-purpose",
                            G_CALLBACK (on_content_type_changed), context);
  g_signal_connect_swapped (context, "notify::input-hints",
                            G_CALLBACK (on_content_type_changed), context);
  context->style_css_nodes =
    g_hash_table_new_full (NULL, NULL, NULL, (GDestroyNotify) unset_css_node);
}
