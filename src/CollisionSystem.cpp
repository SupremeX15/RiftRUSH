#include "CollisionSystem.h"
#include <algorithm>
#include <cmath>

namespace rr {
namespace CollisionSystem {

bool RectsOverlap(Rectangle a, Rectangle b) {
    return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height && a.y + a.height > b.y;
}

bool CircleIntersectsRect(Vector2 center, float radius, Rectangle rect) {
    const float nx = std::max(rect.x, std::min(center.x, rect.x + rect.width));
    const float ny = std::max(rect.y, std::min(center.y, rect.y + rect.height));
    const float dx = center.x - nx;
    const float dy = center.y - ny;
    return dx * dx + dy * dy <= radius * radius;
}

bool CirclesOverlap(Vector2 a, float ra, Vector2 b, float rb) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float r = ra + rb;
    return dx * dx + dy * dy <= r * r;
}

Rectangle Shrink(Rectangle r, float horizontal, float vertical) {
    return {r.x + horizontal, r.y + vertical, std::max(0.0f, r.width - horizontal * 2.0f), std::max(0.0f, r.height - vertical * 2.0f)};
}

float HorizontalOverlap(Rectangle a, Rectangle b) {
    return std::max(0.0f, std::min(a.x + a.width, b.x + b.width) - std::max(a.x, b.x));
}

float VerticalGap(Rectangle a, Rectangle b) {
    const float gapAbove = b.y - (a.y + a.height); // a is below b
    const float gapBelow = a.y - (b.y + b.height); // a is above b
    return std::max(0.0f, std::max(gapAbove, gapBelow));
}

} // namespace CollisionSystem
} // namespace rr
