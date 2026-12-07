#pragma once

#include "geometry.h"

#include <cstddef>
#include <string>
#include <vector>

constexpr std::size_t maxSceneObjects = 100;

class LightSource {
public:
    LightSource() = default;
    LightSource(Point2 position, int rayCount) : position_(position), rayCount_(rayCount) {}
    LightSource(const LightSource&) = default;
    virtual ~LightSource() = default;

    Point2 position() const { return position_; }
    int rayCount() const { return rayCount_; }
    void setPosition(Point2 position) { position_ = position; }
    void setRayCount(int count) { rayCount_ = count; }
    virtual std::vector<Point2> directions() const = 0;

protected:
    Point2 position_;
    int rayCount_ = 24;
};

class PointSource : public LightSource {
public:
    PointSource() = default;
    PointSource(Point2 position, int rayCount = 24) : LightSource(position, rayCount) {}
    PointSource(const PointSource&) = default;
    std::vector<Point2> directions() const override;
};

class SpotSource : public LightSource {
public:
    SpotSource() = default;
    SpotSource(Point2 position, double angle = 0, double spread = 30, int rayCount = 9)
        : LightSource(position, rayCount), angle_(angle), spread_(spread) {}
    SpotSource(const SpotSource&) = default;

    double angle() const { return angle_; }
    double spread() const { return spread_; }
    void setAngle(double value);
    void setSpread(double value) { spread_ = value; }
    std::vector<Point2> directions() const override;

private:
    double angle_ = 0;
    double spread_ = 30;
};

class Scene {
public:
    std::vector<PointSource> points;
    std::vector<SpotSource> spots;
    std::vector<Mirror> mirrors;

    std::size_t objectCount() const { return points.size() + spots.size() + mirrors.size(); }

    void clear();
    bool save(const std::string& path, std::string& error) const;
    bool load(const std::string& path, std::string& error);
};
