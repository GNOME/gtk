/* GSK - The GTK Scene Kit
 *
 * Copyright 2026 Red Hat, Inc.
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

#pragma once

#if !defined (__GSK_H_INSIDE__) && !defined (GTK_COMPILATION)
#error "Only <gsk/gsk.h> can be included directly."
#endif

#include <gsk/gsktypes.h>
#include "gskroundedrectprivate.h"
#include "gdk/gdkdihedralprivate.h"

#include <cairo.h>

G_BEGIN_DECLS

typedef struct _GskReclipse GskReclipse;

struct _GskReclipse
{
  union {
    struct {
      graphene_rect_t bounds;
      graphene_size_t corner[4];
    };
    GskRoundedRect rect;
  };
  float exponent[4];
};

#define GSK_RECLIPSE_INIT(_x,_y,_w,_h) \
    (GskReclipse) { .rect = GSK_ROUNDED_RECT_INIT (_x,_y,_w,_h), \
                    .exponent = { 2, 2, 2, 2 } }

#define GSK_RECLIPSE_INIT_UNIFORM(rr,exp) \
    (GskReclipse) { .rect = *(rr), \
                    .exponent = { (exp), (exp), (exp), (exp) } }

#define GSK_RECLIPSE_INIT_FROM_ROUNDED_RECT(rr,exp) \
    (GskReclipse) { .rect = *(rr), \
                    .exponent[0] = (exp)[0], \
                    .exponent[1] = (exp)[1], \
                    .exponent[2] = (exp)[2], \
                    .exponent[3] = (exp)[3] }

GskReclipse * gsk_reclipse_init                 (GskReclipse            *self,
                                                 const graphene_rect_t  *bounds,
                                                 const graphene_size_t   corner[4],
                                                 float                   exponent[4]);

GskReclipse * gsk_reclipse_init_copy            (GskReclipse            *self,
                                                 const GskReclipse      *reclipse);
GskReclipse * gsk_reclipse_init_from_rect       (GskReclipse            *self,
                                                 const graphene_rect_t  *rect);
GskReclipse * gsk_reclipse_init_from_ellipse    (GskReclipse            *self,
                                                 const graphene_point_t *center,
                                                 float                   rx,
                                                 float                   ry);
GskReclipse * gsk_reclipse_normalize            (GskReclipse            *self);

gboolean      gsk_reclipse_is_rectilinear       (const GskReclipse      *self) G_GNUC_PURE;
gboolean      gsk_reclipse_is_elliptical        (const GskReclipse      *self) G_GNUC_PURE;

gboolean      gsk_reclipse_contains_point       (const GskReclipse      *self,
                                                 const graphene_point_t *point) G_GNUC_PURE;

gboolean      gsk_reclipse_equal                (gconstpointer           rect1,
                                                 gconstpointer           rect2) G_GNUC_PURE;

gboolean      gsk_reclipse_get_largest_cover    (const GskReclipse      *self,
                                                 const graphene_rect_t  *clip,
                                                 graphene_rect_t        *result) G_GNUC_WARN_UNUSED_RESULT;

char *        gsk_reclipse_to_string            (const GskReclipse      *self) G_GNUC_MALLOC;

G_END_DECLS
