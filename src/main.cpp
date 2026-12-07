#include "scene.h"

#include <windows.h>
#include <windowsx.h>

#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
enum Command {
    SelectMode = 101, AddPoint, AddSpot, AddMirror,
    NewScene = 201, ExitApp, RemoveSelected, RotateLeft, RotateRight,
    RotateLeft90, RotateRight90,
    Narrower, Wider, FewerRays, MoreRays, ShowHelp
};
enum class Kind { None, Point, Spot, Mirror };
enum class Mode { Select, Point, Spot, Mirror };
enum class DragPart { Whole, FirstEnd, SecondEnd };

struct Selection {
    Kind kind = Kind::None;
    size_t index = 0;
    DragPart part = DragPart::Whole;
};

std::wstring wide(const std::string& value) {
    if (value.empty()) return {};
    int size = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
    if (size == 0) return L"Ошибка";
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, &result[0], size);
    result.pop_back();
    return result;
}

int roundCoord(double value) { return static_cast<int>(std::lround(value)); }
double distance(Point2 a, Point2 b) { return std::hypot(a.x - b.x, a.y - b.y); }

double segmentDistance(Point2 p, Segment s) {
    double dx = s.end.x - s.start.x;
    double dy = s.end.y - s.start.y;
    double lengthSquared = dx * dx + dy * dy;
    if (lengthSquared < 1e-8) return distance(p, s.start);
    double t = ((p.x - s.start.x) * dx + (p.y - s.start.y) * dy) / lengthSquared;
    t = std::max(0.0, std::min(1.0, t));
    return distance(p, {s.start.x + t * dx, s.start.y + t * dy});
}

void drawLine(HDC dc, Point2 a, Point2 b) {
    MoveToEx(dc, roundCoord(a.x), roundCoord(a.y), nullptr);
    LineTo(dc, roundCoord(b.x), roundCoord(b.y));
}

std::string configPath() {
    char name[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, name, MAX_PATH);
    std::string path(name);
    size_t slash = path.find_last_of("\\/");
    return path.substr(0, slash + 1) + "scene.txt";
}
}

class App {
public:
    int run(HINSTANCE instance, int show);

private:
    static LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);
    void makeMenu();
    void makeButtons();
    void layout();
    RECT canvas() const;
    bool onCanvas(Point2 p) const;
    void setMode(Mode value);
    void refreshSpotButtons();
    void status(const std::wstring& text);
    void paint();
    void drawScene(HDC dc);
    Selection findObject(Point2 p) const;
    void click(Point2 p);
    void move(Point2 p);
    void contextMenu(Point2 p);
    void execute(int command);
    void deleteSelected();
    void saveOnExit();

    HWND window_ = nullptr;
    HWND status_ = nullptr;
    HWND buttons_[6] = {};
    Scene scene_;
    Mode mode_ = Mode::Select;
    Selection selected_;
    bool dragging_ = false;
    bool firstMirrorPoint_ = false;
    Point2 mirrorStart_;
    Point2 lastMouse_;
    std::string file_;
};

int App::run(HINSTANCE instance, int show) {
    file_ = configPath();
    WNDCLASSW cls = {};
    cls.lpfnWndProc = windowProc;
    cls.hInstance = instance;
    cls.lpszClassName = L"RaySceneWindow";
    cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
    cls.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassW(&cls)) return 1;

    window_ = CreateWindowExW(0, cls.lpszClassName, L"Трассировка лучей",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1000, 700,
        nullptr, nullptr, instance, this);
    if (!window_) return 1;

    std::string error;
    DWORD attributes = GetFileAttributesA(file_.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES && !scene_.load(file_, error))
        MessageBoxW(window_, wide(error).c_str(), L"Ошибка загрузки сцены", MB_OK | MB_ICONWARNING);
    ShowWindow(window_, show);
    UpdateWindow(window_);

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}

LRESULT CALLBACK App::windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    App* app = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<App*>(create->lpCreateParams);
        app->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    }
    return app ? app->handle(message, wParam, lParam)
               : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT App::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        makeMenu();
        makeButtons();
        status(L"Выберите инструмент. Для зеркала укажите две точки.");
        return 0;
    case WM_SIZE:
        layout();
        InvalidateRect(window_, nullptr, FALSE);
        return 0;
    case WM_PAINT:
        paint();
        return 0;
    case WM_COMMAND:
        execute(LOWORD(wParam));
        return 0;
    case WM_LBUTTONDOWN: {
        Point2 p{static_cast<double>(GET_X_LPARAM(lParam)), static_cast<double>(GET_Y_LPARAM(lParam))};
        if (onCanvas(p)) click(p);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (dragging_) {
            Point2 p{static_cast<double>(GET_X_LPARAM(lParam)), static_cast<double>(GET_Y_LPARAM(lParam))};
            move(p);
        }
        return 0;
    case WM_LBUTTONUP:
        dragging_ = false;
        ReleaseCapture();
        return 0;
    case WM_RBUTTONUP: {
        Point2 p{static_cast<double>(GET_X_LPARAM(lParam)), static_cast<double>(GET_Y_LPARAM(lParam))};
        if (onCanvas(p)) contextMenu(p);
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_DELETE) deleteSelected();
        if (wParam == VK_ESCAPE) {
            firstMirrorPoint_ = false;
            setMode(Mode::Select);
        }
        return 0;
    case WM_CLOSE:
        saveOnExit();
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window_, message, wParam, lParam);
}

void App::makeMenu() {
    HMENU menu = CreateMenu();
    HMENU file = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, NewScene, L"Новая сцена");
    AppendMenuW(file, MF_STRING, ExitApp, L"Выход");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"Файл");
    HMENU object = CreatePopupMenu();
    AppendMenuW(object, MF_STRING, RemoveSelected, L"Удалить выбранный объект   Del");
    AppendMenuW(object, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(object, MF_STRING, RotateLeft, L"Повернуть на -10°");
    AppendMenuW(object, MF_STRING, RotateRight, L"Повернуть на +10°");
    AppendMenuW(object, MF_STRING, RotateLeft90, L"Повернуть на -90°");
    AppendMenuW(object, MF_STRING, RotateRight90, L"Повернуть на +90°");
    AppendMenuW(object, MF_STRING, Narrower, L"Сузить луч прожектора");
    AppendMenuW(object, MF_STRING, Wider, L"Расширить луч прожектора");
    AppendMenuW(object, MF_STRING, FewerRays, L"Меньше лучей");
    AppendMenuW(object, MF_STRING, MoreRays, L"Больше лучей");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(object), L"Объект");
    HMENU help = CreatePopupMenu();
    AppendMenuW(help, MF_STRING, ShowHelp, L"Как пользоваться");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(help), L"Справка");
    SetMenu(window_, menu);
}

void App::makeButtons() {
    const wchar_t* labels[] = {L"Выбор", L"Источник", L"Прожектор", L"Зеркало"};
    for (int i = 0; i < 4; ++i)
        buttons_[i] = CreateWindowW(L"BUTTON", labels[i], WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            8 + i * 120, 8, 112, 32, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(SelectMode + i)),
            GetModuleHandleW(nullptr), nullptr);
    buttons_[4] = CreateWindowW(L"BUTTON", L"Поворот -90°", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        500, 8, 120, 32, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(RotateLeft90)),
        GetModuleHandleW(nullptr), nullptr);
    buttons_[5] = CreateWindowW(L"BUTTON", L"Поворот +90°", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        628, 8, 120, 32, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(RotateRight90)),
        GetModuleHandleW(nullptr), nullptr);
    refreshSpotButtons();
    status_ = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT,
        8, 0, 700, 22, window_, nullptr, GetModuleHandleW(nullptr), nullptr);
}

void App::layout() {
    RECT client;
    GetClientRect(window_, &client);
    if (status_) MoveWindow(status_, 8, client.bottom - 23, client.right - 16, 20, TRUE);
}

RECT App::canvas() const {
    RECT r;
    GetClientRect(window_, &r);
    r.top = 48;
    r.bottom = std::max(r.top, r.bottom - 26);
    return r;
}

bool App::onCanvas(Point2 p) const {
    RECT r = canvas();
    return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom;
}

void App::setMode(Mode value) {
    mode_ = value;
    firstMirrorPoint_ = false;
    const wchar_t* names[] = {L"Выбор: перетащите объект или его конец.",
        L"Щёлкните на холсте, чтобы добавить источник.",
        L"Щёлкните на холсте, чтобы добавить прожектор.",
        L"Укажите две точки зеркала. Esc — отмена."};
    status(names[static_cast<int>(mode_)]);
    InvalidateRect(window_, nullptr, FALSE);
}

void App::refreshSpotButtons() {
    bool enabled = selected_.kind == Kind::Spot && selected_.index < scene_.spots.size();
    if (buttons_[4]) EnableWindow(buttons_[4], enabled);
    if (buttons_[5]) EnableWindow(buttons_[5], enabled);
}

void App::status(const std::wstring& text) {
    if (status_) SetWindowTextW(status_, text.c_str());
}

void App::paint() {
    PAINTSTRUCT ps;
    HDC screen = BeginPaint(window_, &ps);
    RECT area = canvas();
    if (area.right > 0 && area.bottom > area.top) {
        HDC buffer = CreateCompatibleDC(screen);
        HBITMAP image = CreateCompatibleBitmap(screen, area.right, area.bottom);
        HBITMAP old = reinterpret_cast<HBITMAP>(SelectObject(buffer, image));
        FillRect(buffer, &area, reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        IntersectClipRect(buffer, area.left, area.top, area.right, area.bottom);
        drawScene(buffer);
        BitBlt(screen, area.left, area.top, area.right - area.left,
               area.bottom - area.top, buffer, area.left, area.top, SRCCOPY);
        SelectObject(buffer, old);
        DeleteObject(image);
        DeleteDC(buffer);
    }
    EndPaint(window_, &ps);
}

void App::drawScene(HDC dc) {
    HPEN rayPen = CreatePen(PS_SOLID, 1, RGB(215, 160, 20));
    HPEN oldPen = reinterpret_cast<HPEN>(SelectObject(dc, rayPen));
    auto drawRays = [&](const LightSource& source) {
        for (Point2 direction : source.directions())
            for (const RayPart& part : traceRay(source.position(), direction, scene_.mirrors))
                drawLine(dc, part.start, part.end);
    };
    for (const auto& source : scene_.points) drawRays(source);
    for (const auto& source : scene_.spots) drawRays(source);
    SelectObject(dc, oldPen);
    DeleteObject(rayPen);

    for (size_t i = 0; i < scene_.mirrors.size(); ++i) {
        const Segment& m = scene_.mirrors[i].segment();
        bool active = selected_.kind == Kind::Mirror && selected_.index == i;
        HPEN pen = CreatePen(PS_SOLID, 4, active ? RGB(215, 50, 50) : RGB(50, 90, 190));
        oldPen = reinterpret_cast<HPEN>(SelectObject(dc, pen));
        drawLine(dc, m.start, m.end);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
        if (active) {
            Ellipse(dc, roundCoord(m.start.x) - 5, roundCoord(m.start.y) - 5,
                    roundCoord(m.start.x) + 5, roundCoord(m.start.y) + 5);
            Ellipse(dc, roundCoord(m.end.x) - 5, roundCoord(m.end.y) - 5,
                    roundCoord(m.end.x) + 5, roundCoord(m.end.y) + 5);
        }
    }
    auto marker = [&](Point2 p, bool active, COLORREF color) {
        HBRUSH brush = CreateSolidBrush(active ? RGB(220, 55, 55) : color);
        HBRUSH oldBrush = reinterpret_cast<HBRUSH>(SelectObject(dc, brush));
        Ellipse(dc, roundCoord(p.x) - 7, roundCoord(p.y) - 7,
                roundCoord(p.x) + 7, roundCoord(p.y) + 7);
        SelectObject(dc, oldBrush);
        DeleteObject(brush);
    };
    for (size_t i = 0; i < scene_.points.size(); ++i)
        marker(scene_.points[i].position(), selected_.kind == Kind::Point && selected_.index == i,
               RGB(240, 190, 30));
    for (size_t i = 0; i < scene_.spots.size(); ++i) {
        const auto& spot = scene_.spots[i];
        Point2 p = spot.position();
        marker(p, selected_.kind == Kind::Spot && selected_.index == i, RGB(240, 110, 30));
        Point2 direction = spot.directions()[spot.rayCount() / 2];
        drawLine(dc, p, {p.x + direction.x * 22, p.y + direction.y * 22});
    }
    if (firstMirrorPoint_) {
        HBRUSH brush = CreateSolidBrush(RGB(50, 90, 190));
        HBRUSH oldBrush = reinterpret_cast<HBRUSH>(SelectObject(dc, brush));
        Ellipse(dc, roundCoord(mirrorStart_.x) - 4, roundCoord(mirrorStart_.y) - 4,
                roundCoord(mirrorStart_.x) + 4, roundCoord(mirrorStart_.y) + 4);
        SelectObject(dc, oldBrush);
        DeleteObject(brush);
    }
}

Selection App::findObject(Point2 p) const {
    for (size_t i = scene_.points.size(); i-- > 0;)
        if (distance(p, scene_.points[i].position()) <= 12) return {Kind::Point, i};
    for (size_t i = scene_.spots.size(); i-- > 0;)
        if (distance(p, scene_.spots[i].position()) <= 12) return {Kind::Spot, i};
    for (size_t i = scene_.mirrors.size(); i-- > 0;) {
        Segment m = scene_.mirrors[i].segment();
        if (distance(p, m.start) <= 10) return {Kind::Mirror, i, DragPart::FirstEnd};
        if (distance(p, m.end) <= 10) return {Kind::Mirror, i, DragPart::SecondEnd};
        if (segmentDistance(p, m) <= 8) return {Kind::Mirror, i, DragPart::Whole};
    }
    return {};
}

void App::click(Point2 p) {
    if (mode_ != Mode::Select && scene_.objectCount() >= maxSceneObjects) {
        MessageBoxW(window_, L"Достигнут предел: 100 объектов.", L"Сцена заполнена",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (mode_ == Mode::Point) {
        scene_.points.emplace_back(p);
        selected_ = {Kind::Point, scene_.points.size() - 1};
    } else if (mode_ == Mode::Spot) {
        scene_.spots.emplace_back(p);
        selected_ = {Kind::Spot, scene_.spots.size() - 1};
    } else if (mode_ == Mode::Mirror) {
        if (!firstMirrorPoint_) {
            mirrorStart_ = p;
            firstMirrorPoint_ = true;
            status(L"Теперь укажите второй конец зеркала. Esc — отмена.");
        } else {
            Mirror mirror(mirrorStart_, p);
            if (mirror.valid()) {
                scene_.mirrors.push_back(mirror);
                selected_ = {Kind::Mirror, scene_.mirrors.size() - 1};
                firstMirrorPoint_ = false;
                status(L"Зеркало добавлено. Можно добавить следующее.");
            } else {
                MessageBoxW(window_, L"Концы зеркала должны быть разными.",
                            L"Неверное зеркало", MB_OK | MB_ICONWARNING);
            }
        }
    } else {
        selected_ = findObject(p);
        if (selected_.kind != Kind::None) {
            dragging_ = true;
            lastMouse_ = p;
            SetCapture(window_);
            status(L"Перетащите объект. Правый щелчок — свойства и удаление.");
        }
    }
    refreshSpotButtons();
    InvalidateRect(window_, nullptr, FALSE);
    SetFocus(window_);
}

void App::move(Point2 p) {
    if (selected_.kind == Kind::None) return;
    double dx = p.x - lastMouse_.x;
    double dy = p.y - lastMouse_.y;
    if (selected_.kind == Kind::Point) {
        Point2 old = scene_.points[selected_.index].position();
        scene_.points[selected_.index].setPosition({old.x + dx, old.y + dy});
    } else if (selected_.kind == Kind::Spot) {
        Point2 old = scene_.spots[selected_.index].position();
        scene_.spots[selected_.index].setPosition({old.x + dx, old.y + dy});
    } else if (selected_.kind == Kind::Mirror) {
        Mirror& mirror = scene_.mirrors[selected_.index];
        Segment m = mirror.segment();
        if (selected_.part == DragPart::Whole) mirror.move(dx, dy);
        else if (selected_.part == DragPart::FirstEnd) {
            Point2 changed{m.start.x + dx, m.start.y + dy};
            if (distance(changed, m.end) > 1) mirror.setStart(changed);
        } else {
            Point2 changed{m.end.x + dx, m.end.y + dy};
            if (distance(changed, m.start) > 1) mirror.setEnd(changed);
        }
    }
    lastMouse_ = p;
    InvalidateRect(window_, nullptr, FALSE);
}

void App::contextMenu(Point2 p) {
    selected_ = findObject(p);
    refreshSpotButtons();
    InvalidateRect(window_, nullptr, FALSE);
    HMENU popup = CreatePopupMenu();
    if (selected_.kind == Kind::Point || selected_.kind == Kind::Spot) {
        if (selected_.kind == Kind::Spot) {
            AppendMenuW(popup, MF_STRING, RotateLeft, L"Повернуть на -10°");
            AppendMenuW(popup, MF_STRING, RotateRight, L"Повернуть на +10°");
            AppendMenuW(popup, MF_STRING, RotateLeft90, L"Повернуть на -90°");
            AppendMenuW(popup, MF_STRING, RotateRight90, L"Повернуть на +90°");
            AppendMenuW(popup, MF_STRING, Narrower, L"Сузить на 10°");
            AppendMenuW(popup, MF_STRING, Wider, L"Расширить на 10°");
        }
        AppendMenuW(popup, MF_STRING, FewerRays, L"Уменьшить число лучей");
        AppendMenuW(popup, MF_STRING, MoreRays, L"Увеличить число лучей");
        AppendMenuW(popup, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(popup, MF_STRING, RemoveSelected, L"Удалить");
    } else if (selected_.kind == Kind::Mirror) {
        AppendMenuW(popup, MF_STRING, RemoveSelected, L"Удалить зеркало");
    } else {
        AppendMenuW(popup, MF_STRING, ShowHelp, L"Как пользоваться");
    }
    POINT screen{roundCoord(p.x), roundCoord(p.y)};
    ClientToScreen(window_, &screen);
    TrackPopupMenu(popup, TPM_RIGHTBUTTON, screen.x, screen.y, 0, window_, nullptr);
    DestroyMenu(popup);
}

void App::deleteSelected() {
    if (selected_.kind == Kind::Point) scene_.points.erase(scene_.points.begin() + selected_.index);
    if (selected_.kind == Kind::Spot) scene_.spots.erase(scene_.spots.begin() + selected_.index);
    if (selected_.kind == Kind::Mirror) scene_.mirrors.erase(scene_.mirrors.begin() + selected_.index);
    selected_ = {};
    refreshSpotButtons();
    InvalidateRect(window_, nullptr, FALSE);
}

void App::execute(int command) {
    if (command >= SelectMode && command <= AddMirror) {
        setMode(static_cast<Mode>(command - SelectMode));
    } else if (command == NewScene) {
        if (MessageBoxW(window_, L"Очистить сцену?", L"Новая сцена",
                        MB_YESNO | MB_ICONQUESTION) == IDYES) {
            scene_.clear(); selected_ = {}; setMode(Mode::Select);
            refreshSpotButtons();
        }
    } else if (command == ExitApp) {
        SendMessageW(window_, WM_CLOSE, 0, 0);
    } else if (command == RemoveSelected) {
        deleteSelected();
    } else if (command == ShowHelp) {
        MessageBoxW(window_,
            L"1. Выберите инструмент сверху и щёлкните на холсте.\n"
            L"2. Для зеркала укажите начало и конец.\n"
            L"3. В режиме «Выбор» перетаскивайте объекты и концы зеркал.\n"
            L"4. Правый щелчок по объекту открывает его команды.\n"
            L"5. Delete удаляет выбранное, Esc отменяет добавление зеркала.\n"
            L"6. При выходе сцена сохраняется в scene.txt рядом с программой.",
            L"Справка", MB_OK | MB_ICONINFORMATION);
    } else if (selected_.kind == Kind::Spot && selected_.index < scene_.spots.size()) {
        SpotSource& spot = scene_.spots[selected_.index];
        if (command == RotateLeft) spot.setAngle(spot.angle() - 10);
        if (command == RotateRight) spot.setAngle(spot.angle() + 10);
        if (command == RotateLeft90) spot.setAngle(spot.angle() - 90);
        if (command == RotateRight90) spot.setAngle(spot.angle() + 90);
        if (command == Narrower) spot.setSpread(std::max(0.0, spot.spread() - 10));
        if (command == Wider) spot.setSpread(std::min(360.0, spot.spread() + 10));
        if (command == FewerRays) spot.setRayCount(std::max(1, spot.rayCount() - 2));
        if (command == MoreRays) spot.setRayCount(std::min(144, spot.rayCount() + 2));
        InvalidateRect(window_, nullptr, FALSE);
    } else if (selected_.kind == Kind::Point && selected_.index < scene_.points.size()) {
        PointSource& point = scene_.points[selected_.index];
        if (command == FewerRays) point.setRayCount(std::max(1, point.rayCount() - 4));
        if (command == MoreRays) point.setRayCount(std::min(144, point.rayCount() + 4));
        InvalidateRect(window_, nullptr, FALSE);
    }
    SetFocus(window_);
}

void App::saveOnExit() {
    std::string error;
    if (scene_.save(file_, error)) {
        DestroyWindow(window_);
    } else {
        std::wstring message = L"Не удалось сохранить сцену: " + wide(error) +
            L"\n\nЗакрыть программу без сохранения?";
        if (MessageBoxW(window_, message.c_str(), L"Ошибка сохранения",
                        MB_YESNO | MB_ICONERROR) == IDYES)
            DestroyWindow(window_);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    App app;
    return app.run(instance, show);
}
