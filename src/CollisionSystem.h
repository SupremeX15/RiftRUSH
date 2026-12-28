#pragma once
#include "raylib.h"

namespace rr {

// Stateless collision helpers shared by gameplay, self-tests and near-miss scoring.
namespace CollisionSystem {

bool RectsOverlap(Rectangle a, Rectangle b);
bool CircleIntersectsRect(Vector2 center, float radius, Rectangle rect);
bool CirclesOverlap(Vector2 a, float ra, Vector2 b, float rb);
Rectangle Shrink(Rectangle r, float horizontal, float vertical);
// Vertical clearance between two horizontally overlapping rectangles (0 when they overlap).
float VerticalGap(Rectangle a, Rectangle b);
// How much two rectangles overlap horizontally (0 if separated).
float HorizontalOverlap(Rectangle a, Rectangle b);

} // namespace CollisionSystem

} // namespace rr
