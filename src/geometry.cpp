#include "geometry.h"

#include <cmath>
#include <limits>

namespace {
constexpr double epsilon = 1e-8;
constexpr double freeRayLength = 10000.0;

Point2 subtract(Point2 a, Point2 b) { return {a.x - b.x, a.y - b.y}; }
double dot(Point2 a, Point2 b) { return a.x * b.x + a.y * b.y; }
double cross(Point2 a, Point2 b) { return a.x * b.y - a.y * b.x; }
double length(Point2 a) { return std::sqrt(dot(a, a)); }
}

void Mirror::move(double dx, double dy) {
    segment_.start.x += dx;
    segment_.start.y += dy;
    segment_.end.x += dx;
    segment_.end.y += dy;
}

bool Mirror::valid() const {
    return std::isfinite(segment_.start.x) && std::isfinite(segment_.start.y) &&
           std::isfinite(segment_.end.x) && std::isfinite(segment_.end.y) &&
           length(subtract(segment_.end, segment_.start)) > epsilon;
}

std::vector<RayPart> traceRay(Point2 origin, Point2 direction,
                              const std::vector<Mirror>& mirrors,
                              int maxReflections) {
    std::vector<RayPart> result;
    const double directionLength = length(direction);
    if (!std::isfinite(directionLength) || directionLength <= epsilon || maxReflections < 0)
        return result;
    direction.x /= directionLength;
    direction.y /= directionLength;

    for (int step = 0; step <= maxReflections; ++step) {
        double nearest = std::numeric_limits<double>::infinity();
        const Mirror* hitMirror = nullptr;
        for (const Mirror& mirror : mirrors) {
            if (!mirror.valid()) continue;
            const Segment& m = mirror.segment();
            Point2 side = subtract(m.end, m.start);
            const double denominator = cross(direction, side);
            if (std::abs(denominator) < epsilon) continue;
            Point2 toMirror = subtract(m.start, origin);
            const double distance = cross(toMirror, side) / denominator;
            const double position = cross(toMirror, direction) / denominator;
            if (distance > epsilon && distance < nearest &&
                position >= -epsilon && position <= 1.0 + epsilon) {
                nearest = distance;
                hitMirror = &mirror;
            }
        }

        if (!hitMirror) {
            result.push_back({origin, {origin.x + direction.x * freeRayLength,
                                       origin.y + direction.y * freeRayLength}});
            break;
        }

        Point2 hit{origin.x + direction.x * nearest, origin.y + direction.y * nearest};
        result.push_back({origin, hit});
        if (step == maxReflections) break;

        Point2 side = subtract(hitMirror->segment().end, hitMirror->segment().start);
        const double sideLength = length(side);
        side.x /= sideLength;
        side.y /= sideLength;
        const double projection = dot(direction, side);
        direction = {2 * projection * side.x - direction.x,
                     2 * projection * side.y - direction.y};
        origin = hit;
    }
    return result;
}
