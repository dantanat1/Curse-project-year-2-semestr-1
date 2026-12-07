#include "geometry.h"
#include "scene.h"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
bool near(double a, double b) { return std::abs(a - b) < 1e-6; }
}

int main() {
    std::vector<Mirror> mirrors{{{0, 0}, {100, 0}}};
    auto reflected = traceRay({50, 50}, {1, -1}, mirrors);
    assert(reflected.size() == 2);
    assert(near(reflected[0].end.x, 100));
    assert(near(reflected[0].end.y, 0));
    assert(reflected[1].end.x > reflected[1].start.x);
    assert(reflected[1].end.y > reflected[1].start.y);

    auto missed = traceRay({50, 50}, {-1, 0}, mirrors);
    assert(missed.size() == 1);
    auto parallel = traceRay({50, 50}, {1, 0}, mirrors);
    assert(parallel.size() == 1);
    auto invalid = traceRay({50, 50}, {0, 0}, mirrors);
    assert(invalid.empty());

    PointSource point({10, 20}, 8);
    SpotSource spot({30, 40}, 45, 30, 9);
    assert(point.directions().size() == 8);
    assert(spot.directions().size() == 9);
    spot.setAngle(spot.angle() + 90);
    assert(near(spot.angle(), 135));
    spot.setAngle(spot.angle() - 90);
    assert(near(spot.angle(), 45));

    Scene original;
    original.points.push_back(point);
    original.spots.push_back(spot);
    original.mirrors = mirrors;
    auto file = std::filesystem::temp_directory_path() / "ray_scene_test.txt";
    std::string error;
    assert(original.save(file.string(), error));
    Scene restored;
    assert(restored.load(file.string(), error));
    assert(restored.points.size() == 1 && restored.spots.size() == 1 && restored.mirrors.size() == 1);
    assert(near(restored.spots[0].angle(), 45));
    assert(near(restored.mirrors[0].segment().end.x, 100));

    std::ofstream broken(file, std::ios::trunc);
    broken << "RAY_SCENE 1\nMIRROR 1 1 1 1\n";
    broken.close();
    assert(!restored.load(file.string(), error));
    assert(restored.points.size() == 1); // ошибка файла не стирает открытую сцену
    std::filesystem::remove(file);
}
