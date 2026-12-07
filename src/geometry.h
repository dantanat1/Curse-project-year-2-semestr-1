#pragma once

#include <vector>

struct Point2 {
    double x = 0;
    double y = 0;
};

struct Segment {
    Point2 start;
    Point2 end;
};

class Mirror {
public:
    Mirror() = default;
    Mirror(Point2 first, Point2 second) : segment_{first, second} {}
    Mirror(const Mirror&) = default;

    const Segment& segment() const { return segment_; }
    void move(double dx, double dy);
    void setStart(Point2 p) { segment_.start = p; }
    void setEnd(Point2 p) { segment_.end = p; }
    bool valid() const;

private:
    Segment segment_;
};

struct RayPart {
    Point2 start;
    Point2 end;
};

// Находит путь одного луча. Последний участок заканчивается далеко за холстом.
std::vector<RayPart> traceRay(Point2 origin, Point2 direction,
                              const std::vector<Mirror>& mirrors,
                              int maxReflections = 12);
