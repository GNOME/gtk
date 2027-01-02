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

#include "config.h"

#include "gskreclipseprivate.h"
#include "gskdebugprivate.h"
#include "gskrectprivate.h"

#include <tgmath.h>

/*< private >
 * GskReclipse:
 *
 * A GskReclipse is a GskRoundedRect with an additional superellipse
 * exponent for each corner, allowing more general shapes to specified,
 * such as squircles.
 *
 * A GskReclipse can be cast to a GskRoundedRect, in contexts where
 * the exponents are not relevant.
 *
 * The name is a portmaneaux of 'rectangle ellipse'.
 */

GskReclipse *
gsk_reclipse_init (GskReclipse           *self,
                   const graphene_rect_t *bounds,
                   const graphene_size_t  corner[4],
                   float                  exponent[4])
{
  self->bounds = *bounds;
  self->corner[GSK_CORNER_TOP_LEFT] = corner[GSK_CORNER_TOP_LEFT];
  self->corner[GSK_CORNER_TOP_RIGHT] = corner[GSK_CORNER_TOP_RIGHT];
  self->corner[GSK_CORNER_BOTTOM_RIGHT] = corner[GSK_CORNER_BOTTOM_RIGHT];
  self->corner[GSK_CORNER_BOTTOM_LEFT] = corner[GSK_CORNER_BOTTOM_LEFT];
  self->exponent[GSK_CORNER_TOP_LEFT] = exponent[GSK_CORNER_TOP_LEFT];
  self->exponent[GSK_CORNER_TOP_RIGHT] = exponent[GSK_CORNER_TOP_RIGHT];
  self->exponent[GSK_CORNER_BOTTOM_RIGHT] = exponent[GSK_CORNER_BOTTOM_RIGHT];
  self->exponent[GSK_CORNER_BOTTOM_LEFT] = exponent[GSK_CORNER_BOTTOM_LEFT];

  return self;
}

GskReclipse *
gsk_reclipse_init_copy (GskReclipse       *self,
                        const GskReclipse *reclipse)
{
  *self = *reclipse;

  return self;
}

GskReclipse *
gsk_reclipse_init_from_rect (GskReclipse           *self,
                             const graphene_rect_t *rect)
{
  self->bounds = *rect;
  self->corner[GSK_CORNER_TOP_LEFT] = (graphene_size_t) { 0, 0 };
  self->corner[GSK_CORNER_TOP_RIGHT] = (graphene_size_t) { 0, 0 };
  self->corner[GSK_CORNER_BOTTOM_RIGHT] = (graphene_size_t) { 0, 0 };
  self->corner[GSK_CORNER_BOTTOM_LEFT] = (graphene_size_t) { 0, 0 };
  self->exponent[GSK_CORNER_TOP_LEFT] = 2;
  self->exponent[GSK_CORNER_TOP_RIGHT] = 2;
  self->exponent[GSK_CORNER_BOTTOM_RIGHT] = 2;
  self->exponent[GSK_CORNER_BOTTOM_LEFT] = 2;

  return self;
}

GskReclipse *
gsk_reclipse_init_from_ellipse (GskReclipse            *self,
                                const graphene_point_t *center,
                                float                   rx,
                                float                   ry)
{
  self->bounds.origin.x = center->x - rx;
  self->bounds.origin.y = center->y - ry;
  self->bounds.size.width = 2 * rx;
  self->bounds.size.height = 2 * ry;
  self->corner[GSK_CORNER_TOP_LEFT] = (graphene_size_t) { rx, ry };
  self->corner[GSK_CORNER_TOP_RIGHT] = (graphene_size_t) { rx, ry };
  self->corner[GSK_CORNER_BOTTOM_RIGHT] = (graphene_size_t) { rx, ry };
  self->corner[GSK_CORNER_BOTTOM_LEFT] = (graphene_size_t) { rx, ry };
  self->exponent[GSK_CORNER_TOP_LEFT] = 2;
  self->exponent[GSK_CORNER_TOP_RIGHT] = 2;
  self->exponent[GSK_CORNER_BOTTOM_RIGHT] = 2;
  self->exponent[GSK_CORNER_BOTTOM_LEFT] = 2;

  return self;
}

GskReclipse *
gsk_reclipse_normalize (GskReclipse *self)
{
  gsk_rounded_rect_normalize ((GskRoundedRect *) self);

  return self;
}

gboolean
gsk_reclipse_is_elliptical (const GskReclipse *self)
{
  for (unsigned int i = 0; i < 4; i++)
    {
      if (self->exponent[i] != 2)
        return FALSE;
    }

  return TRUE;
}

gboolean
gsk_reclipse_is_rectilinear (const GskReclipse *self)
{
  return gsk_rounded_rect_is_rectilinear ((const GskRoundedRect *) self);
}

static inline gboolean
corner_contains_point (const graphene_size_t  *corner,
                       const graphene_point_t *point,
                       float                   exponent)
{
  if (corner->width == 0 || corner->height == 0)
    return FALSE;

  if (exponent == 2)
    return (point->x * point->x) / (corner->width * corner->width) +
           (point->y * point->y) / (corner->height * corner->height) <= 1;
  else
    return pow (fabs (point->x / corner->width), exponent) +
           pow (fabs (point->y / corner->height), exponent) <= 1;
}

typedef enum
{
  INSIDE,
  OUTSIDE_TOP_LEFT,
  OUTSIDE_TOP_RIGHT,
  OUTSIDE_BOTTOM_LEFT,
  OUTSIDE_BOTTOM_RIGHT,
  OUTSIDE
} Location;

static Location
gsk_reclipse_locate_point (const GskReclipse      *self,
                           const graphene_point_t *point)
{
  float px, py;
  float ox, oy;

  ox = self->bounds.origin.x + self->bounds.size.width;
  oy = self->bounds.origin.y + self->bounds.size.height;

  if (point->x < self->bounds.origin.x ||
      point->y < self->bounds.origin.y ||
      point->x > ox ||
      point->y > oy)
    return OUTSIDE;

  px = self->bounds.origin.x + self->corner[GSK_CORNER_TOP_LEFT].width - point->x;
  py = self->bounds.origin.y + self->corner[GSK_CORNER_TOP_LEFT].height - point->y;
  if (px > 0 && py > 0 &&
      !corner_contains_point (&self->corner[GSK_CORNER_TOP_LEFT],
                              &GRAPHENE_POINT_INIT (px, py),
                              self->exponent[GSK_CORNER_TOP_LEFT]))
    return OUTSIDE_TOP_LEFT;

  px = ox - self->corner[GSK_CORNER_TOP_RIGHT].width - point->x;
  py = self->bounds.origin.y + self->corner[GSK_CORNER_TOP_RIGHT].height - point->y;
  if (px < 0 && py > 0 &&
      !corner_contains_point (&self->corner[GSK_CORNER_TOP_RIGHT],
                              &GRAPHENE_POINT_INIT (px, py),
                              self->exponent[GSK_CORNER_TOP_RIGHT]))
    return OUTSIDE_TOP_RIGHT;

  px = self->bounds.origin.x + self->corner[GSK_CORNER_BOTTOM_LEFT].width - point->x;
  py = oy - self->corner[GSK_CORNER_BOTTOM_LEFT].height - point->y;
  if (px > 0 && py < 0 &&
      !corner_contains_point (&self->corner[GSK_CORNER_BOTTOM_LEFT],
                              &GRAPHENE_POINT_INIT (px, py),
                              self->exponent[GSK_CORNER_BOTTOM_LEFT]))
    return OUTSIDE_BOTTOM_LEFT;

  px = ox - self->corner[GSK_CORNER_BOTTOM_RIGHT].width - point->x;
  py = oy - self->corner[GSK_CORNER_BOTTOM_RIGHT].height - point->y;
  if (px < 0 && py < 0 &&
      !corner_contains_point (&self->corner[GSK_CORNER_BOTTOM_RIGHT],
                              &GRAPHENE_POINT_INIT (px, py),
                              self->exponent[GSK_CORNER_BOTTOM_RIGHT]))
    return OUTSIDE_BOTTOM_RIGHT;

  return INSIDE;
}

gboolean
gsk_reclipse_contains_point (const GskReclipse      *self,
                             const graphene_point_t *point)
{
  return gsk_reclipse_locate_point (self, point) == INSIDE;
}

gboolean
gsk_reclipse_equal (gconstpointer rect1,
                    gconstpointer rect2)
{
  const GskReclipse *self1 = rect1;
  const GskReclipse *self2 = rect2;

  return gsk_rounded_rect_equal (rect1, rect2) &&
         self1->exponent[GSK_CORNER_TOP_LEFT] == self2->exponent[GSK_CORNER_TOP_LEFT] &&
         self1->exponent[GSK_CORNER_TOP_RIGHT] == self2->exponent[GSK_CORNER_TOP_RIGHT] &&
         self1->exponent[GSK_CORNER_BOTTOM_RIGHT] == self2->exponent[GSK_CORNER_BOTTOM_RIGHT] &&
         self1->exponent[GSK_CORNER_BOTTOM_LEFT] == self2->exponent[GSK_CORNER_BOTTOM_LEFT];
}

/*< private >
 * gsk_reclipse_get_largest_cover:
 * @self: the reclipse to intersect with
 * @clip: the rectangle to intersect
 * @result: (out caller-allocates): The resulting rectangle
 *
 * Computes the largest rectangle that is fully covered by both
 * the given rect and the reclipse.
 *
 * In particular, this function respects corners, so
 *
 *     gsk_reclipse_get_largest_cover (self, &self->bounds, &rect)
 *
 * can be used to compute a decomposition for the reclipse itself.
 *
 * Returns: true if the result is nonempty.
 */
gboolean
gsk_reclipse_get_largest_cover (const GskReclipse     *self,
                                const graphene_rect_t *clip,
                                graphene_rect_t       *result)
{
  /* Note this works because the rounded rect implementation
   * avoids the corners entirely.
   */
  return gsk_rounded_rect_get_largest_cover (&self->rect, clip, result);
}
