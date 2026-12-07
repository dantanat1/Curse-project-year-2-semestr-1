#include "scene.h"

#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
constexpr double pi = 3.14159265358979323846;

bool validPoint(Point2 p) {
    return std::isfinite(p.x) && std::isfinite(p.y) &&
           std::abs(p.x) <= 100000 && std::abs(p.y) <= 100000;
}

bool validCount(int count) { return count >= 1 && count <= 144; }
bool validSpot(const SpotSource& s) {
    return validPoint(s.position()) && validCount(s.rayCount()) &&
           std::isfinite(s.angle()) && std::isfinite(s.spread()) &&
           s.spread() >= 0 && s.spread() <= 360;
}

Point2 fromDegrees(double angle) {
    const double radians = angle * pi / 180.0;
    return {std::cos(radians), std::sin(radians)};
}
}

std::vector<Point2> PointSource::directions() const {
    std::vector<Point2> result;
    if (!validCount(rayCount_)) return result;
    for (int i = 0; i < rayCount_; ++i)
        result.push_back(fromDegrees(360.0 * i / rayCount_));
    return result;
}

void SpotSource::setAngle(double value) {
    angle_ = std::fmod(value, 360.0);
    if (angle_ < 0) angle_ += 360.0;
}

std::vector<Point2> SpotSource::directions() const {
    std::vector<Point2> result;
    if (!validSpot(*this)) return result;
    for (int i = 0; i < rayCount_; ++i) {
        const double offset = rayCount_ == 1 ? 0 :
            -spread_ / 2 + spread_ * i / (rayCount_ - 1);
        result.push_back(fromDegrees(angle_ + offset));
    }
    return result;
}

void Scene::clear() {
    points.clear();
    spots.clear();
    mirrors.clear();
}

bool Scene::save(const std::string& path, std::string& error) const {
    error.clear();
    if (objectCount() > maxSceneObjects) {
        error = "Слишком много объектов в сцене."; return false;
    }
    for (const auto& source : points) {
        if (!validPoint(source.position()) || !validCount(source.rayCount())) {
            error = "В сцене есть некорректный точечный источник."; return false;
        }
    }
    for (const auto& source : spots) {
        if (!validSpot(source)) { error = "В сцене есть некорректный прожектор."; return false; }
    }
    for (const auto& mirror : mirrors) {
        if (!mirror.valid() || !validPoint(mirror.segment().start) ||
            !validPoint(mirror.segment().end)) {
            error = "В сцене есть некорректное зеркало."; return false;
        }
    }

    std::ofstream out(path, std::ios::trunc);
    if (!out) { error = "Не удалось открыть файл для записи."; return false; }
    out << "RAY_SCENE 1\n" << std::setprecision(17);
    for (const auto& source : points) {
        out << "POINT " << source.position().x << ' ' << source.position().y
            << ' ' << source.rayCount() << '\n';
    }
    for (const auto& source : spots) {
        out << "SPOT " << source.position().x << ' ' << source.position().y << ' '
            << source.angle() << ' ' << source.spread() << ' ' << source.rayCount() << '\n';
    }
    for (const auto& mirror : mirrors) {
        const auto& m = mirror.segment();
        out << "MIRROR " << m.start.x << ' ' << m.start.y << ' '
            << m.end.x << ' ' << m.end.y << '\n';
    }
    out.flush();
    if (!out) { error = "Не удалось записать файл."; return false; }
    return true;
}

bool Scene::load(const std::string& path, std::string& error) {
    error.clear();
    std::ifstream in(path);
    if (!in) { error = "Не удалось открыть файл сцены."; return false; }
    std::string firstLine;
    if (!std::getline(in, firstLine) || firstLine != "RAY_SCENE 1") {
        error = "Неверный формат файла сцены."; return false;
    }
    Scene loaded;
    std::string line;
    int lineNumber = 1;
    try {
        while (std::getline(in, line)) {
            ++lineNumber;
            if (line.empty()) continue;
            std::istringstream row(line);
            std::string type;
            row >> type;
            if (type == "POINT") {
                Point2 p;
                int count;
                if (!(row >> p.x >> p.y >> count) || !validPoint(p) || !validCount(count))
                    throw std::runtime_error("Ошибка в строке " + std::to_string(lineNumber));
                loaded.points.emplace_back(p, count);
            } else if (type == "SPOT") {
                Point2 p;
                double angle, spread;
                int count;
                if (!(row >> p.x >> p.y >> angle >> spread >> count))
                    throw std::runtime_error("Ошибка в строке " + std::to_string(lineNumber));
                SpotSource source(p, angle, spread, count);
                if (!validSpot(source))
                    throw std::runtime_error("Ошибка в строке " + std::to_string(lineNumber));
                loaded.spots.push_back(source);
            } else if (type == "MIRROR") {
                Point2 a, b;
                if (!(row >> a.x >> a.y >> b.x >> b.y) || !validPoint(a) || !validPoint(b))
                    throw std::runtime_error("Ошибка в строке " + std::to_string(lineNumber));
                Mirror mirror(a, b);
                if (!mirror.valid())
                    throw std::runtime_error("Ошибка в строке " + std::to_string(lineNumber));
                loaded.mirrors.push_back(mirror);
            } else {
                throw std::runtime_error("Неизвестный объект в строке " + std::to_string(lineNumber));
            }
            std::string extra;
            if (row >> extra)
                throw std::runtime_error("Лишние данные в строке " + std::to_string(lineNumber));
            if (loaded.objectCount() > maxSceneObjects)
                throw std::runtime_error("Слишком много объектов в файле.");
        }
        if (in.bad()) throw std::runtime_error("Ошибка чтения файла.");
    } catch (const std::exception& problem) {
        error = problem.what();
        return false;
    }
    *this = loaded;
    return true;
}
