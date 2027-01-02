// =============================================================================
//  Puzzle2D.hpp — подсистема 2D пиксельного исследования и головоломок.
//
//  Это «режим Omori»: игрок ходит пиксельным героем по маленькой комнате
//  (WASD / стрелки), осматривает предметы клавишей E / Пробел и собирает улики.
//  Режим встраивается в нативное ядро EngineCore и вызывается из новеллы
//  узлом типа «Exploration» (см. EngineEditor).
//
//  Идея графики: вся карта 15×10 тайлов (по 16×16 пикселей, итого 240×160)
//  один раз «запекается» в текстуру попиксельно, а на экран выводится с
//  ЦЕЛОЧИСЛЕННЫМ масштабом (x3, x4...) и фильтром "nearest" — получается
//  чёткий пиксель-арт без размытия и с минимальной нагрузкой на GPU.
//
//  Стандарт: C++17, SFML 3.1. Кодировка файла: UTF-8 (флаг /utf-8 в CMake).
// =============================================================================
#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace Puzzle2D {

// ---------------------------------------------------------------------------
//  Константы геометрии (в «родных» пикселях пиксель-арта)
// ---------------------------------------------------------------------------
constexpr int kTilePx = 16;                  // размер одного тайла
constexpr int kMapW = 15;                    // ширина карты в тайлах
constexpr int kMapH = 10;                    // высота карты в тайлах
constexpr int kNativeW = kMapW * kTilePx;    // 240 — родная ширина карты
constexpr int kNativeH = kMapH * kTilePx;    // 160 — родная высота карты
constexpr float kWalkSpeed = 54.0f;          // скорость героя, родных пикселей в секунду
constexpr float kInteractRadius = 24.0f;     // радиус взаимодействия (1.5 тайла)

// ---------------------------------------------------------------------------
//  Перечисления
// ---------------------------------------------------------------------------

// Тип тайла карты. Определяет внешний вид и проходимость.
enum class TileType {
    FloorWood,     // деревянный пол (проходим)
    Rug,           // ковёр (проходим)
    WallRoom,      // стена комнаты (стена)
    WindowRain,    // окно с дождём (стена)
    Desk,          // письменный стол (стена, но предмет можно осмотреть сбоку)
    Bed,           // кровать (стена)
    ForestGround,  // лесная земля (проходима)
    PineTree,      // сосна (стена)
    ShrineStone,   // камень святилища (стена)
    ArchiveFloor,  // стеклянный пол Архива (проходим)
    VoidWall,      // бездна за краем Архива (стена)
    ExitDoor       // дверь / портал выхода (стена, осматривается)
};

// Иконка интерактивного объекта (рисуется 16×16 пикселей).
enum class ObjectIcon { CluePaper, Key, Shard, Mirror, Photo, Note, Switch, Exit };

// Фоновая атмосфера комнаты (анимированные частицы поверх карты).
enum class Ambient { None, Rain, Fireflies, Shards };

// ---------------------------------------------------------------------------
//  Структуры данных
// ---------------------------------------------------------------------------

// Интерактивный объект на карте (улика, зеркало, дверь и т.д.).
struct PuzzleObject {
    std::string id;            // внутренний идентификатор
    std::string name;          // название (показывается в подсказке [E] ...)
    std::string inspectText;   // текст в окне осмотра
    int tileX = 0;             // позиция в тайлах по X
    int tileY = 0;             // позиция в тайлах по Y
    ObjectIcon icon = ObjectIcon::CluePaper;
    bool required = false;     // обязательна ли улика для завершения комнаты
    bool collected = false;    // уже осмотрена / активирована
    int orderIndex = 0;        // 0 = любой порядок; 1..N = строгий порядок активации
};

// Графические ресурсы режима (создаются один раз при старте комнаты).
struct Visuals {
    sf::Texture map;                    // запечённая карта 240×160
    std::vector<sf::Texture> player;    // 8 кадров героя: направление*2 + кадр шага
    std::vector<sf::Texture> icons;     // иконки объектов (8) + «запертый выход» (9-я)
};

// Полное состояние текущей головоломки.
struct PuzzleState {
    bool active = false;                 // режим сейчас активен
    std::string preset;                  // имя пресета
    std::string title;                   // заголовок комнаты в HUD
    std::string introText;               // вступительный текст
    sf::Color accentColor{46, 158, 122}; // акцентный цвет интерфейса комнаты
    sf::Color tint{0, 0, 0, 0};          // цветовая «дымка» поверх карты
    Ambient ambient = Ambient::None;     // анимированная атмосфера
    int theme = 0;                       // 0 = комната, 1 = лес, 2 = Архив

    std::vector<TileType> tiles;         // kMapW*kMapH тайлов
    std::vector<PuzzleObject> objects;   // интерактивные объекты

    float playerX = 0.0f;                // позиция «ног» героя (родные пиксели)
    float playerY = 0.0f;
    int facing = 0;                      // 0 = вниз, 1 = вверх, 2 = влево, 3 = вправо
    float walkTimer = 0.0f;              // таймер анимации шага
    bool moving = false;                 // идёт ли герой в этом кадре

    int requiredTotal = 0;               // сколько обязательных улик нужно
    int requiredCollected = 0;           // сколько уже собрано
    int optionalTotal = 0;               // всего необязательных секретов
    int optionalCollected = 0;           // найдено секретов
    int mistakes = 0;                    // ошибки в порядке активации
    int nextOrderExpected = 1;           // какой номер зеркала ожидается следующим
    bool hasExit = false;                // есть ли объект-выход

    bool dialogOpen = false;             // открыто окно осмотра
    std::string dialogTitle;
    std::string dialogBody;
    bool readyToFinish = false;          // после закрытия окна комната завершается

    float clock = 0.0f;                  // общее время для анимаций
    float fade = 1.0f;                   // затемнение при входе (1 → 0)

    std::unique_ptr<Visuals> vis;        // текстуры

    // Кэш переноса строк окна осмотра (чтобы не считать каждый кадр).
    std::vector<std::string> wrapCache;
    std::string wrapSource;
    float wrapWidth = 0.0f;
    unsigned wrapSize = 0;
};

// ---------------------------------------------------------------------------
//  Мелкие вспомогательные функции
// ---------------------------------------------------------------------------

// Находится ли тайл внутри карты.
inline bool InBounds(int x, int y) { return x >= 0 && y >= 0 && x < kMapW && y < kMapH; }

// Непроходимые тайлы.
inline bool IsSolid(TileType t) {
    switch (t) {
        case TileType::WallRoom:
        case TileType::WindowRain:
        case TileType::Desk:
        case TileType::Bed:
        case TileType::PineTree:
        case TileType::ShrineStone:
        case TileType::VoidWall:
        case TileType::ExitDoor:
            return true;
        default:
            return false;
    }
}

// Детерминированный «шум» по координате — для естественной россыпи пикселей.
inline std::uint32_t Hash(int x, int y, int seed = 0) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u +
                      static_cast<std::uint32_t>(seed) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// Осветлить/затемнить цвет на d единиц по каждому каналу.
inline sf::Color Shade(sf::Color c, int d) {
    auto cl = [](int v) { return static_cast<std::uint8_t>(std::clamp(v, 0, 255)); };
    return sf::Color(cl(c.r + d), cl(c.g + d), cl(c.b + d), c.a);
}

// Разбор цвета вида #RRGGBB / RRGGBB. При ошибке возвращает fallback.
inline sf::Color ParseHex(const std::string& hex, sf::Color fallback) {
    std::string s = hex;
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(0, 1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.size() != 6) return fallback;
    try {
        const unsigned long v = std::stoul(s, nullptr, 16);
        return sf::Color(static_cast<std::uint8_t>((v >> 16) & 0xFF),
                         static_cast<std::uint8_t>((v >> 8) & 0xFF),
                         static_cast<std::uint8_t>(v & 0xFF));
    } catch (...) {
        return fallback;
    }
}

// «Холст» для попиксельного рисования пиксель-арта.
struct Canvas {
    sf::Image img;
    int w;
    int h;
    Canvas(int W, int H, sf::Color fill = sf::Color::Transparent)
        : img(sf::Vector2u{static_cast<unsigned>(W), static_cast<unsigned>(H)}, fill), w(W), h(H) {}
    // Поставить один пиксель (с защитой от выхода за границы).
    void Px(int x, int y, sf::Color c) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        img.setPixel(sf::Vector2u{static_cast<unsigned>(x), static_cast<unsigned>(y)}, c);
    }
    // Залить прямоугольник.
    void Rect(int x, int y, int rw, int rh, sf::Color c) {
        for (int yy = y; yy < y + rh; ++yy)
            for (int xx = x; xx < x + rw; ++xx) Px(xx, yy, c);
    }
};

// Создать текстуру из холста (фильтр «nearest» = чёткие пиксели).
inline bool MakeTexture(const Canvas& cv, sf::Texture& out) {
    if (!out.loadFromImage(cv.img)) return false;
    out.setSmooth(false);
    return true;
}

// ---------------------------------------------------------------------------
//  Рисование тайлов (каждый тайл — 16×16 пикселей)
// ---------------------------------------------------------------------------
inline void PaintTile(Canvas& cv, int ox, int oy, TileType t, int tx, int ty,
                      int theme, const PuzzleState& s) {
    auto P = [&](int x, int y, sf::Color c) { cv.Px(ox + x, oy + y, c); };
    auto R = [&](int x, int y, int w, int h, sf::Color c) { cv.Rect(ox + x, oy + y, w, h, c); };
    auto N = [&](int x, int y, int seed) { return static_cast<int>(Hash(tx * kTilePx + x, ty * kTilePx + y, seed) % 100u); };
    // Сосед по тайлам (за пределами карты считается бездной).
    auto Nb = [&](int dx, int dy) {
        const int nx = tx + dx;
        const int ny = ty + dy;
        if (!InBounds(nx, ny)) return TileType::VoidWall;
        return s.tiles[static_cast<std::size_t>(ny * kMapW + nx)];
    };

    switch (t) {
        case TileType::FloorWood: {
            for (int y = 0; y < kTilePx; ++y)
                for (int x = 0; x < kTilePx; ++x) {
                    sf::Color c(124, 86, 58);
                    c = Shade(c, N(x, y, 1) / 8 - 6);          // лёгкий шум дерева
                    if (y % 8 == 7) c = sf::Color(88, 58, 38); // шов между досками
                    const int seamX = (((y / 8) + ty) % 2 == 0) ? 11 : 4;
                    if (x == seamX && y % 8 != 7) c = Shade(c, -22);
                    P(x, y, c);
                }
            break;
        }
        case TileType::Rug: {
            for (int y = 0; y < kTilePx; ++y)
                for (int x = 0; x < kTilePx; ++x) {
                    sf::Color c(116, 44, 66);
                    if ((x + y) % 8 == 0 || (x - y + 32) % 8 == 0) c = sf::Color(156, 70, 98);
                    if (x % 8 == 4 && y % 8 == 4) c = sf::Color(214, 170, 110);
                    // золотая кайма по открытым краям ковра
                    const sf::Color gold(200, 150, 96);
                    if (Nb(-1, 0) != TileType::Rug && x < 2) c = gold;
                    if (Nb(1, 0) != TileType::Rug && x > 13) c = gold;
                    if (Nb(0, -1) != TileType::Rug && y < 2) c = gold;
                    if (Nb(0, 1) != TileType::Rug && y > 13) c = gold;
                    P(x, y, c);
                }
            break;
        }
        case TileType::WallRoom: {
            for (int y = 0; y < kTilePx; ++y)
                for (int x = 0; x < kTilePx; ++x) {
                    sf::Color c = (x % 4 == 0) ? sf::Color(58, 52, 86) : sf::Color(66, 60, 96);
                    if (y == 10) c = sf::Color(112, 102, 152);        // верхняя планка плинтуса
                    if (y > 10) c = sf::Color(44, 36, 62);            // плинтус
                    if (y == 11) c = sf::Color(98, 88, 138);
                    if (y == 0) c = Shade(c, -10);
                    P(x, y, c);
                }
            break;
        }
        case TileType::WindowRain: {
            PaintTile(cv, ox, oy, TileType::WallRoom, tx, ty, theme, s);
            R(3, 1, 10, 9, sf::Color(196, 184, 160));                 // рама
            for (int y = 2; y < 9; ++y)
                for (int x = 4; x < 12; ++x) {
                    const int g = (y - 2) * 4;
                    P(x, y, sf::Color(static_cast<std::uint8_t>(34 + g), static_cast<std::uint8_t>(58 + g), static_cast<std::uint8_t>(96 + g)));
                }
            R(7, 2, 2, 7, sf::Color(196, 184, 160));                   // вертикальный переплёт
            R(4, 5, 8, 1, sf::Color(196, 184, 160));                   // горизонтальный переплёт
            P(5, 3, sf::Color(140, 170, 210)); P(6, 4, sf::Color(120, 150, 196));
            P(9, 6, sf::Color(140, 170, 210)); P(10, 7, sf::Color(120, 150, 196));
            break;
        }
        case TileType::Desk: {
            PaintTile(cv, ox, oy, TileType::FloorWood, tx, ty, theme, s);
            R(1, 3, 14, 11, sf::Color(150, 104, 66));                  // столешница
            R(1, 3, 14, 1, sf::Color(178, 130, 88));                   // блик
            R(1, 12, 14, 2, sf::Color(100, 68, 42));                   // передняя кромка
            R(4, 5, 4, 5, sf::Color(236, 230, 214));                   // лист бумаги
            R(5, 6, 2, 1, sf::Color(150, 150, 172)); R(5, 8, 2, 1, sf::Color(150, 150, 172));
            R(9, 6, 4, 4, sf::Color(232, 216, 172));                   // второй лист
            P(11, 5, sf::Color(220, 60, 60));                          // карандаш
            break;
        }
        case TileType::Bed: {
            PaintTile(cv, ox, oy, TileType::FloorWood, tx, ty, theme, s);
            const sf::Color frame(96, 60, 40);
            R(0, 0, 16, 16, sf::Color(86, 108, 168));                  // одеяло
            for (int y = 0; y < 16; y += 5) R(0, y, 16, 1, sf::Color(112, 136, 196)); // складки
            if (Nb(0, -1) != TileType::Bed) {                          // изголовье и подушка
                R(0, 0, 16, 4, frame);
                R(2, 4, 12, 5, sf::Color(238, 236, 246));
                R(2, 8, 12, 1, sf::Color(196, 194, 214));
            }
            if (Nb(-1, 0) != TileType::Bed) R(0, 0, 2, 16, frame);
            if (Nb(1, 0) != TileType::Bed) R(14, 0, 2, 16, frame);
            if (Nb(0, 1) != TileType::Bed) R(0, 13, 16, 3, frame);
            break;
        }
        case TileType::ForestGround: {
            for (int y = 0; y < kTilePx; ++y)
                for (int x = 0; x < kTilePx; ++x) {
                    sf::Color c(26, 44, 40);
                    const int n = N(x, y, 3);
                    if (n % 9 == 0) c = sf::Color(44, 76, 56);          // травинка
                    else if (n % 23 == 0) c = sf::Color(74, 82, 90);    // камешек
                    else if (n % 7 == 0) c = Shade(c, 8);
                    P(x, y, c);
                }
            break;
        }
        case TileType::PineTree: {
            PaintTile(cv, ox, oy, TileType::ForestGround, tx, ty, theme, s);
            R(7, 11, 2, 5, sf::Color(74, 50, 36));                     // ствол
            for (int r = 0; r < 12; ++r) {                             // треугольная крона
                const int hw = 1 + (r * 7) / 11;
                const sf::Color c = ((r / 3) % 2 == 0) ? sf::Color(18, 56, 46) : sf::Color(28, 84, 62);
                R(8 - hw, r, hw * 2, 1, c);
                P(8 - hw, r, sf::Color(52, 114, 82));                  // блик на левом краю
            }
            break;
        }
        case TileType::ShrineStone: {
            for (int y = 0; y < kTilePx; ++y)
                for (int x = 0; x < kTilePx; ++x) {
                    sf::Color c(92, 98, 112);
                    if (y % 8 == 0) c = sf::Color(64, 70, 84);                       // горизонтальный шов
                    if ((x + ((y / 8) % 2) * 8) % 16 == 0) c = sf::Color(64, 70, 84); // вертикальный шов
                    if (N(x, y, 5) % 6 == 0 && y < 8) c = sf::Color(58, 96, 70);      // мох
                    P(x, y, c);
                }
            if (Nb(0, -1) != TileType::ShrineStone) R(0, 0, 16, 1, sf::Color(132, 140, 156));
            break;
        }
        case TileType::ArchiveFloor: {
            for (int y = 0; y < kTilePx; ++y)
                for (int x = 0; x < kTilePx; ++x) {
                    sf::Color c(24, 20, 44);
                    if (x > y) c = sf::Color(30, 26, 54);                    // грань стекла
                    if (x == 0 || y == 0) c = sf::Color(58, 48, 104);        // контур плитки
                    if (x + y == 15) c = sf::Color(110, 92, 190);            // диагональный блик
                    if (N(x, y, 7) % 40 == 0) c = sf::Color(170, 150, 240);  // искорка
                    P(x, y, c);
                }
            break;
        }
        case TileType::VoidWall: {
            for (int y = 0; y < kTilePx; ++y)
                for (int x = 0; x < kTilePx; ++x) {
                    sf::Color c(10, 8, 22);
                    const int n = N(x, y, 9);
                    if (n % 53 == 0) c = sf::Color(140, 120, 220);           // звезда
                    else if (n % 97 == 0) c = sf::Color(80, 70, 160);
                    P(x, y, c);
                }
            // Светящаяся кромка у границы с проходимым стеклом.
            const sf::Color rim(70, 56, 130);
            if (Nb(0, 1) == TileType::ArchiveFloor) R(0, 14, 16, 2, rim);
            if (Nb(0, -1) == TileType::ArchiveFloor) R(0, 0, 16, 2, rim);
            if (Nb(-1, 0) == TileType::ArchiveFloor) R(0, 0, 2, 16, rim);
            if (Nb(1, 0) == TileType::ArchiveFloor) R(14, 0, 2, 16, rim);
            break;
        }
        case TileType::ExitDoor: {
            if (theme == 2) {                                              // портал Архива
                PaintTile(cv, ox, oy, TileType::VoidWall, tx, ty, theme, s);
                for (int y = 0; y < 16; ++y)
                    for (int x = 0; x < 16; ++x) {
                        const float dx = (x - 7.5f) / 6.5f;
                        const float dy = (y - 8.5f) / 8.0f;
                        const float d = std::sqrt(dx * dx + dy * dy);
                        if (d < 1.0f) {
                            const int k = static_cast<int>((1.0f - d) * 150.0f);
                            P(x, y, sf::Color(static_cast<std::uint8_t>(90 + k), static_cast<std::uint8_t>(60 + k / 2), 220));
                        }
                    }
            } else {                                                       // деревянная дверь
                PaintTile(cv, ox, oy, TileType::WallRoom, tx, ty, theme, s);
                R(2, 0, 12, 16, sf::Color(70, 44, 30));                    // коробка
                R(3, 1, 10, 15, sf::Color(120, 78, 48));                   // полотно
                R(4, 2, 8, 5, sf::Color(98, 62, 38));                      // верхняя панель
                R(4, 9, 8, 6, sf::Color(98, 62, 38));                      // нижняя панель
                R(10, 8, 2, 2, sf::Color(236, 196, 92));                   // ручка
            }
            break;
        }
    }
}

// ---------------------------------------------------------------------------
//  Рисование героя (Рен) — 4 направления × 2 кадра шага, 16×16
// ---------------------------------------------------------------------------
inline void PaintPlayerFrame(Canvas& cv, int facing, int frame) {
    const sf::Color hair(24, 22, 30), skin(240, 206, 176), jacket(44, 46, 58), shirt(112, 118, 132);
    const sf::Color pants(32, 34, 46), shoe(18, 18, 24), strap(150, 96, 56), eye(30, 30, 40);
    // Ноги с анимацией шага: на кадре 1 одна нога приподнята.
    auto Legs = [&]() {
        cv.Rect(5, 13, 3, 2, pants);
        cv.Rect(8, 13, 3, 2, pants);
        if (frame == 0) {
            cv.Rect(5, 15, 3, 1, shoe);
            cv.Rect(8, 15, 3, 1, shoe);
        } else {
            cv.Rect(5, 14, 3, 1, shoe);
            cv.Rect(8, 15, 3, 1, shoe);
        }
    };
    if (facing == 0) {                              // вниз (лицом к зрителю)
        cv.Rect(5, 1, 6, 3, hair);
        cv.Rect(4, 3, 1, 3, hair); cv.Rect(11, 3, 1, 3, hair);
        cv.Rect(5, 4, 6, 4, skin);
        cv.Rect(5, 4, 6, 1, hair);                  // чёлка
        cv.Px(6, 6, eye); cv.Px(9, 6, eye);
        cv.Rect(7, 8, 2, 1, skin);                  // шея
        cv.Rect(4, 9, 8, 4, jacket);
        cv.Rect(7, 9, 2, 4, shirt);                 // футболка в разрезе пиджака
        cv.Rect(3, 9, 1, 4, jacket); cv.Rect(12, 9, 1, 4, jacket);
        cv.Px(3, 13, skin); cv.Px(12, 13, skin);
        cv.Px(12, 12, strap);                       // кожаный браслет
        Legs();
    } else if (facing == 1) {                       // вверх (спиной)
        cv.Rect(5, 1, 6, 7, hair);
        cv.Rect(4, 3, 1, 3, hair); cv.Rect(11, 3, 1, 3, hair);
        cv.Rect(7, 8, 2, 1, skin);
        cv.Rect(4, 9, 8, 4, jacket);
        cv.Rect(3, 9, 1, 4, jacket); cv.Rect(12, 9, 1, 4, jacket);
        cv.Px(3, 13, skin); cv.Px(12, 13, skin);
        Legs();
    } else {                                        // влево / вправо (рисуем влево, потом отражаем)
        Canvas tmp(16, 16);
        tmp.Rect(5, 1, 6, 4, hair);
        tmp.Rect(4, 4, 4, 4, skin);
        tmp.Rect(8, 4, 3, 4, hair);                 // затылок
        tmp.Px(5, 6, eye);
        tmp.Rect(7, 8, 2, 1, skin);
        tmp.Rect(5, 9, 6, 4, jacket);
        tmp.Rect(7, 9, 2, 4, Shade(jacket, 10));    // рука
        tmp.Px(7, 13, skin);
        tmp.Px(7, 12, strap);
        if (frame == 0) {
            tmp.Rect(5, 13, 3, 2, pants); tmp.Rect(8, 13, 3, 2, pants);
            tmp.Rect(5, 15, 3, 1, shoe);  tmp.Rect(8, 15, 3, 1, shoe);
        } else {
            tmp.Rect(6, 13, 2, 2, pants); tmp.Rect(8, 13, 3, 2, pants);
            tmp.Rect(5, 15, 3, 1, shoe);  tmp.Rect(9, 14, 3, 1, shoe);
        }
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 16; ++x) {
                const sf::Color c = tmp.img.getPixel(sf::Vector2u{static_cast<unsigned>(facing == 2 ? x : 15 - x), static_cast<unsigned>(y)});
                if (c.a != 0) cv.Px(x, y, c);
            }
    }
}

// ---------------------------------------------------------------------------
//  Рисование иконок объектов, 16×16
// ---------------------------------------------------------------------------
inline void PaintIcon(Canvas& cv, ObjectIcon icon, bool lockedExit = false) {
    switch (icon) {
        case ObjectIcon::CluePaper:
            cv.Rect(3, 2, 10, 12, sf::Color(236, 230, 212));
            cv.Rect(10, 2, 3, 3, sf::Color(200, 194, 176));
            for (int y = 6; y <= 11; y += 2) cv.Rect(5, y, 6, 1, sf::Color(120, 120, 150));
            cv.Rect(5, 12, 3, 1, sf::Color(200, 60, 70));
            break;
        case ObjectIcon::Key:
            for (int y = 1; y <= 9; ++y)
                for (int x = 2; x <= 10; ++x) {
                    const float dx = x - 6.0f, dy = y - 5.0f;
                    const float d = std::sqrt(dx * dx + dy * dy);
                    if (d <= 3.4f && d >= 1.6f) cv.Px(x, y + 2, sf::Color(224, 176, 70));
                }
            cv.Rect(9, 7, 6, 2, sf::Color(224, 176, 70));
            cv.Rect(12, 9, 1, 2, sf::Color(224, 176, 70));
            cv.Rect(14, 9, 1, 2, sf::Color(224, 176, 70));
            cv.Px(5, 5, sf::Color(255, 226, 130)); cv.Px(10, 7, sf::Color(255, 226, 130));
            break;
        case ObjectIcon::Shard: {
            const int hw[12] = {1, 2, 3, 3, 4, 4, 4, 3, 3, 2, 2, 1};
            for (int i = 0; i < 12; ++i) {
                const int y = 2 + i;
                cv.Rect(8 - hw[i], y, hw[i] * 2, 1, sf::Color(120, 200, 240));
                cv.Px(8 - hw[i], y, sf::Color(220, 250, 255));
                cv.Px(7 + hw[i], y, sf::Color(70, 130, 190));
            }
            cv.Px(7, 5, sf::Color::White); cv.Px(6, 6, sf::Color::White);
            break;
        }
        case ObjectIcon::Mirror:
            cv.Rect(2, 1, 12, 14, sf::Color(196, 150, 84));
            cv.Rect(3, 2, 10, 12, sf::Color(126, 150, 196));
            for (int i = 0; i < 6; ++i) cv.Px(4 + i, 11 - i, sf::Color(220, 236, 255));
            cv.Rect(6, 0, 4, 1, sf::Color(226, 186, 110));
            break;
        case ObjectIcon::Photo:
            cv.Rect(2, 2, 12, 12, sf::Color(214, 196, 160));
            cv.Rect(3, 3, 10, 10, sf::Color(60, 66, 80));
            cv.Rect(7, 5, 3, 3, sf::Color(200, 200, 216));
            cv.Rect(5, 9, 7, 3, sf::Color(120, 126, 150));
            break;
        case ObjectIcon::Note:
            cv.Rect(3, 4, 10, 8, sf::Color(232, 214, 160));
            for (int i = 0; i < 5; ++i) cv.Px(3 + i * 2, 4 + i, sf::Color(190, 168, 110));
            cv.Rect(8, 8, 2, 2, sf::Color(190, 50, 60));
            break;
        case ObjectIcon::Switch:
            cv.Rect(4, 11, 8, 3, sf::Color(90, 96, 110));
            cv.Rect(7, 4, 2, 8, sf::Color(200, 200, 210));
            cv.Rect(7, 2, 2, 3, sf::Color(230, 70, 80));
            break;
        case ObjectIcon::Exit: {
            const sf::Color c = lockedExit ? sf::Color(220, 70, 90) : sf::Color(255, 230, 140);
            cv.Rect(7, 1, 2, 3, c);
            for (int r = 0; r < 6; ++r) cv.Rect(4 + r, 4 + r, 8 - 2 * r, 1, c);
            break;
        }
    }
}

// ---------------------------------------------------------------------------
//  Построение комнат (пресеты)
// ---------------------------------------------------------------------------
inline void FillTiles(PuzzleState& s, TileType t) { s.tiles.assign(static_cast<std::size_t>(kMapW * kMapH), t); }
inline void SetTile(PuzzleState& s, int x, int y, TileType t) {
    if (InBounds(x, y)) s.tiles[static_cast<std::size_t>(y * kMapW + x)] = t;
}
inline void RectTiles(PuzzleState& s, int x, int y, int w, int h, TileType t) {
    for (int yy = y; yy < y + h; ++yy)
        for (int xx = x; xx < x + w; ++xx) SetTile(s, xx, yy, t);
}
inline void AddObject(PuzzleState& s, const std::string& id, const std::string& name, const std::string& text,
                      int x, int y, ObjectIcon icon, bool required, int order = 0) {
    PuzzleObject o;
    o.id = id; o.name = name; o.inspectText = text;
    o.tileX = x; o.tileY = y; o.icon = icon; o.required = required; o.orderIndex = order;
    s.objects.push_back(std::move(o));
}
// Поставить героя на тайл (x, y).
inline void PlacePlayer(PuzzleState& s, int tx, int ty) {
    s.playerX = tx * kTilePx + kTilePx * 0.5f;
    s.playerY = ty * kTilePx + 12.0f;
}

// Пресет 1: комната Юны (пролог).
inline void BuildYunaRoom(PuzzleState& s) {
    s.theme = 0; s.ambient = Ambient::Rain;
    s.tint = sf::Color(10, 14, 44, 36);
    if (s.title.empty()) s.title = "Комната Юны";
    s.introText = "Юна исчезла, а в её комнате остались следы. Осмотри комнату: найди улики и выходи через дверь. "
                  "Герой идёт на WASD или стрелки, осмотр — клавиша E или Пробел.";
    FillTiles(s, TileType::FloorWood);
    RectTiles(s, 0, 0, kMapW, 1, TileType::WallRoom);
    for (int x : {3, 7, 11}) SetTile(s, x, 0, TileType::WindowRain);
    RectTiles(s, 0, 1, 1, kMapH, TileType::WallRoom);
    RectTiles(s, kMapW - 1, 1, 1, kMapH, TileType::WallRoom);
    RectTiles(s, 0, kMapH - 1, kMapW, 1, TileType::WallRoom);
    SetTile(s, 7, kMapH - 1, TileType::ExitDoor);
    RectTiles(s, 1, 1, 2, 2, TileType::Bed);          // кровать Юны
    RectTiles(s, 10, 1, 2, 1, TileType::Desk);        // письменный стол
    RectTiles(s, 6, 3, 5, 3, TileType::Rug);          // ковёр

    AddObject(s, "desk", "Стол с рисунками",
              "Весь стол завален рисунками: парящие осколки стекла, в которых отражаются знакомые лица, "
              "и тёмный лес с ключом. На обороте одного листа: «Он просит не забывать».",
              10, 1, ObjectIcon::CluePaper, true);
    AddObject(s, "key", "Латунный ключ-кулон",
              "Старый отцовский ключ на цепочке. Металл холодный, как лёд. Юна никогда не снимала его — "
              "значит, ключ оставили специально.",
              12, 3, ObjectIcon::Key, true);
    AddObject(s, "mio_photo", "Выпавший портрет Мио",
              "Лист завалился за кровать: коротковолосая девочка с трещинками на шее. "
              "Подпись внизу — «Мио». Кажется, это пропавшая два года назад школьница.",
              1, 3, ObjectIcon::Photo, false);
    AddObject(s, "door", "Дверь в коридор", "Комната осмотрена. Можно выходить.", 7, kMapH - 1, ObjectIcon::Exit, false);
    PlacePlayer(s, 7, 7);
}

// Пресет 2: Туманная чаща и святилище (глава 1).
inline void BuildMistyShrine(PuzzleState& s) {
    s.theme = 1; s.ambient = Ambient::Fireflies;
    s.tint = sf::Color(4, 12, 34, 58);
    if (s.title.empty()) s.title = "Туманная чаща — святилище";
    s.introText = "Светлячки выводят к старому святилищу. Вокруг мерцают три осколка памяти. "
                  "Собери их все, затем обратись к алтарю.";
    FillTiles(s, TileType::ForestGround);
    RectTiles(s, 0, 0, kMapW, 1, TileType::PineTree);
    RectTiles(s, 0, kMapH - 1, kMapW, 1, TileType::PineTree);
    RectTiles(s, 0, 1, 1, kMapH - 2, TileType::PineTree);
    RectTiles(s, kMapW - 1, 1, 1, kMapH - 2, TileType::PineTree);
    for (auto p : std::vector<std::pair<int, int>>{{3, 2}, {11, 2}, {2, 6}, {12, 6}, {5, 7}, {10, 7}, {6, 1}, {9, 1}})
        SetTile(s, p.first, p.second, TileType::PineTree);
    RectTiles(s, 6, 3, 3, 2, TileType::ShrineStone);

    AddObject(s, "shard1", "Осколок памяти", "В стекле дрожит летнее море и смех маленькой девочки. Это воспоминание Юны.",
              3, 4, ObjectIcon::Shard, true);
    AddObject(s, "shard2", "Осколок памяти", "В отражении — дождливая дорога и свет фар. Осколок остро режет пальцы.",
              11, 4, ObjectIcon::Shard, true);
    AddObject(s, "shard3", "Осколок памяти", "Тихий голос шепчет: «Не забывай». Осколок тёплый, словно живой.",
              7, 7, ObjectIcon::Shard, true);
    AddObject(s, "mio_note", "Старая записка Мио",
              "Размокший листок: «Если найдёшь это — не верь зеркалам. Я оставила имя у святилища». Подпись: М.",
              2, 1, ObjectIcon::Note, false);
    AddObject(s, "altar", "Алтарь святилища", "Алтарь вспыхивает, принимая осколки. Туман расступается.",
              7, 4, ObjectIcon::Exit, false);
    PlacePlayer(s, 7, 8);
}

// Пресет 3: Стеклянный Архив — головоломка порядка (глава 3).
inline void BuildGlassLabyrinth(PuzzleState& s) {
    s.theme = 2; s.ambient = Ambient::Shards;
    s.tint = sf::Color(30, 10, 60, 30);
    if (s.title.empty()) s.title = "Стеклянный Архив — Зал зеркал";
    s.introText = "Три зеркала хранят воспоминания Юны. Активируй их в правильном порядке — табличка в зале подскажет, в каком.";
    FillTiles(s, TileType::VoidWall);
    RectTiles(s, 1, 1, 13, 8, TileType::ArchiveFloor);
    SetTile(s, 5, 4, TileType::VoidWall);
    SetTile(s, 9, 4, TileType::VoidWall);
    SetTile(s, 7, 0, TileType::ExitDoor);

    AddObject(s, "mirror_rain", "Зеркало Дождя", "В зеркале — ночная дорога под ливнем. Пять лет назад. Зеркало вспыхивает холодным светом.",
              3, 6, ObjectIcon::Mirror, true, 1);
    AddObject(s, "mirror_key", "Зеркало Ключа", "В зеркале маленький Рен вкладывает латунный ключ в ладонь сестры: «Если потеряешься — я найду». Зеркало теплеет.",
              11, 6, ObjectIcon::Mirror, true, 2);
    AddObject(s, "mirror_sea", "Зеркало Моря", "В зеркале — тёплый берег и смеющаяся Юна. Последнее воспоминание, которое она берегла. Зеркало вспыхивает золотом.",
              7, 2, ObjectIcon::Mirror, true, 3);
    AddObject(s, "plaque", "Табличка Хранителя",
              "«Архив забирает воспоминания в том порядке, в каком Юна их прятала: сначала боль (Дождь), потом клятву (Ключ), "
              "последней — мечту (Море). Чтобы вернуть их — повтори её путь».",
              7, 7, ObjectIcon::Note, false);
    AddObject(s, "portal", "Портал Архива", "Все зеркала горят. Портал открыт — путь к сердцу Архива свободен.",
              7, 0, ObjectIcon::Exit, false);
    PlacePlayer(s, 7, 8);
}

// ---------------------------------------------------------------------------
//  Разбор пользовательской карты (preset = "custom")
//
//  Формат (строки разделяются переводом строки, пустые и «#» — игнорируются):
//    title=Название комнаты
//    intro=Вступительный текст
//    theme=room|forest|archive
//    ambient=none|rain|fireflies|shards
//    start=7,8
//    row=###############        (до 10 строк по 15 символов)
//    obj=x,y,icon,required(0/1),order,Название,Текст осмотра
//
//  Символы карты: # стена, W окно, . пол, r ковёр, D стол, B кровать, X дверь,
//                 f земля, T сосна, S камень святилища, a стекло Архива, v бездна.
// ---------------------------------------------------------------------------
inline std::vector<std::string> SplitLimit(const std::string& str, char delim, std::size_t maxParts) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (parts.size() + 1 < maxParts) {
        const std::size_t pos = str.find(delim, start);
        if (pos == std::string::npos) break;
        parts.push_back(str.substr(start, pos - start));
        start = pos + 1;
    }
    parts.push_back(str.substr(start));
    return parts;
}
inline std::string Trim(const std::string& in) {
    std::size_t a = 0, b = in.size();
    while (a < b && std::isspace(static_cast<unsigned char>(in[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(in[b - 1]))) --b;
    return in.substr(a, b - a);
}
inline std::string Lower(std::string in) {
    for (auto& ch : in) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return in;
}
inline TileType TileFromChar(char c, int theme) {
    switch (c) {
        case '#': return TileType::WallRoom;
        case 'W': return TileType::WindowRain;
        case 'r': return TileType::Rug;
        case 'D': return TileType::Desk;
        case 'B': return TileType::Bed;
        case 'X': return TileType::ExitDoor;
        case 'f': return TileType::ForestGround;
        case 'T': return TileType::PineTree;
        case 'S': return TileType::ShrineStone;
        case 'a': return TileType::ArchiveFloor;
        case 'v': return TileType::VoidWall;
        case '.': break;
        default: break;
    }
    return theme == 1 ? TileType::ForestGround : (theme == 2 ? TileType::ArchiveFloor : TileType::FloorWood);
}
inline ObjectIcon IconFromName(const std::string& nameIn) {
    const std::string n = Lower(nameIn);
    if (n == "key") return ObjectIcon::Key;
    if (n == "shard") return ObjectIcon::Shard;
    if (n == "mirror") return ObjectIcon::Mirror;
    if (n == "photo") return ObjectIcon::Photo;
    if (n == "note") return ObjectIcon::Note;
    if (n == "switch") return ObjectIcon::Switch;
    if (n == "exit") return ObjectIcon::Exit;
    return ObjectIcon::CluePaper;
}

inline bool ParseCustom(PuzzleState& s, const std::string& spec) {
    std::istringstream in(spec);
    std::string line;
    std::vector<std::string> rows;
    int startX = 7, startY = 8;
    std::vector<std::string> objLines;
    while (std::getline(in, line)) {
        line = Trim(line);
        if (line.empty() || line[0] == '#') {
            if (line.rfind("row=", 0) != 0) continue;
        }
        if (line.rfind("title=", 0) == 0) s.title = Trim(line.substr(6));
        else if (line.rfind("intro=", 0) == 0) s.introText = Trim(line.substr(6));
        else if (line.rfind("theme=", 0) == 0) {
            const std::string v = Lower(Trim(line.substr(6)));
            s.theme = v == "forest" ? 1 : (v == "archive" ? 2 : 0);
        } else if (line.rfind("ambient=", 0) == 0) {
            const std::string v = Lower(Trim(line.substr(8)));
            s.ambient = v == "rain" ? Ambient::Rain : (v == "fireflies" ? Ambient::Fireflies : (v == "shards" ? Ambient::Shards : Ambient::None));
        } else if (line.rfind("start=", 0) == 0) {
            const auto p = SplitLimit(line.substr(6), ',', 2);
            if (p.size() == 2) { try { startX = std::stoi(p[0]); startY = std::stoi(p[1]); } catch (...) {} }
        } else if (line.rfind("row=", 0) == 0) rows.push_back(line.substr(4));
        else if (line.rfind("obj=", 0) == 0) objLines.push_back(line.substr(4));
    }
    if (rows.empty()) return false;

    const TileType wall = s.theme == 1 ? TileType::PineTree : (s.theme == 2 ? TileType::VoidWall : TileType::WallRoom);
    FillTiles(s, wall);
    for (std::size_t y = 0; y < rows.size() && y < static_cast<std::size_t>(kMapH); ++y)
        for (std::size_t x = 0; x < rows[y].size() && x < static_cast<std::size_t>(kMapW); ++x)
            SetTile(s, static_cast<int>(x), static_cast<int>(y), TileFromChar(rows[y][x], s.theme));

    for (const auto& ol : objLines) {
        const auto f = SplitLimit(ol, ',', 7);
        if (f.size() < 7) continue;
        try {
            const int ox = std::stoi(Trim(f[0]));
            const int oy = std::stoi(Trim(f[1]));
            if (!InBounds(ox, oy)) continue;
            const bool req = Trim(f[3]) == "1";
            const int order = std::stoi(Trim(f[4]));
            AddObject(s, "obj" + std::to_string(s.objects.size()), Trim(f[5]), Trim(f[6]), ox, oy,
                      IconFromName(Trim(f[2])), req, std::max(0, order));
        } catch (...) {}
    }
    if (s.title.empty()) s.title = "Пользовательская комната";
    if (s.introText.empty()) s.introText = "Осмотри комнату. WASD — идти, E — осмотреть.";
    s.tint = sf::Color(10, 10, 30, 30);
    PlacePlayer(s, std::clamp(startX, 0, kMapW - 1), std::clamp(startY, 0, kMapH - 1));
    return true;
}

// ---------------------------------------------------------------------------
//  Запекание графики и запуск комнаты
// ---------------------------------------------------------------------------
inline void BakeVisuals(PuzzleState& s) {
    s.vis = std::make_unique<Visuals>();
    // Карта.
    Canvas map(kNativeW, kNativeH);
    for (int ty = 0; ty < kMapH; ++ty)
        for (int tx = 0; tx < kMapW; ++tx)
            PaintTile(map, tx * kTilePx, ty * kTilePx, s.tiles[static_cast<std::size_t>(ty * kMapW + tx)], tx, ty, s.theme, s);
    MakeTexture(map, s.vis->map);
    // Герой: 4 направления × 2 кадра.
    for (int facing = 0; facing < 4; ++facing)
        for (int frame = 0; frame < 2; ++frame) {
            Canvas cv(16, 16);
            PaintPlayerFrame(cv, facing, frame);
            sf::Texture tex;
            MakeTexture(cv, tex);
            s.vis->player.push_back(std::move(tex));
        }
    // Иконки: 8 штук + «запертый выход».
    for (int i = 0; i < 8; ++i) {
        Canvas cv(16, 16);
        PaintIcon(cv, static_cast<ObjectIcon>(i), false);
        sf::Texture tex;
        MakeTexture(cv, tex);
        s.vis->icons.push_back(std::move(tex));
    }
    Canvas locked(16, 16);
    PaintIcon(locked, ObjectIcon::Exit, true);
    sf::Texture lockedTex;
    MakeTexture(locked, lockedTex);
    s.vis->icons.push_back(std::move(lockedTex));
}

// Открыть окно осмотра.
inline void OpenDialog(PuzzleState& s, const std::string& title, const std::string& body) {
    s.dialogOpen = true;
    s.dialogTitle = title;
    s.dialogBody = body;
    s.wrapSource.clear();
}

// Сбросить режим (освободить текстуры).
inline void Reset(PuzzleState& s) { s = PuzzleState(); }

// Запустить комнату по имени пресета или текстовой конфигурации.
inline bool Start(PuzzleState& s, const std::string& presetOrConfig, const std::string& title, sf::Color accent) {
    Reset(s);
    s.active = true;
    s.accentColor = accent;
    s.title = title;
    const std::string key = Lower(Trim(presetOrConfig));
    s.preset = key;
    bool ok = true;
    if (key == "yuna_room") BuildYunaRoom(s);
    else if (key == "misty_shrine") BuildMistyShrine(s);
    else if (key == "glass_labyrinth") BuildGlassLabyrinth(s);
    else {
        ok = ParseCustom(s, presetOrConfig);
        if (!ok) {                                  // безопасный запасной вариант
            s.preset = "yuna_room";
            s.title = title;
            BuildYunaRoom(s);
        }
    }
    // Подсчёт улик.
    for (const auto& o : s.objects) {
        if (o.icon == ObjectIcon::Exit) { s.hasExit = true; continue; }
        if (o.required) ++s.requiredTotal;
        else ++s.optionalTotal;
    }
    BakeVisuals(s);
    OpenDialog(s, s.title, s.introText);
    return ok;
}

// ---------------------------------------------------------------------------
//  Логика
// ---------------------------------------------------------------------------

// Пересекается ли «ножная» рамка героя (8×5) со стенами в точке (cx, cy).
inline bool Blocked(const PuzzleState& s, float cx, float cy) {
    const float xs[2] = {cx - 4.0f, cx + 4.0f};
    const float ys[2] = {cy - 4.0f, cy + 1.0f};
    for (float x : xs)
        for (float y : ys) {
            const int tx = static_cast<int>(std::floor(x / kTilePx));
            const int ty = static_cast<int>(std::floor(y / kTilePx));
            if (!InBounds(tx, ty)) return true;
            if (IsSolid(s.tiles[static_cast<std::size_t>(ty * kMapW + tx)])) return true;
        }
    return false;
}

// Найти ближайший осматриваемый объект (с приоритетом по направлению взгляда).
inline int FindNearest(const PuzzleState& s) {
    static const float fx[4] = {0.0f, 0.0f, -1.0f, 1.0f};
    static const float fy[4] = {1.0f, -1.0f, 0.0f, 0.0f};
    int best = -1;
    float bestScore = 1e9f;
    for (std::size_t i = 0; i < s.objects.size(); ++i) {
        const auto& o = s.objects[i];
        // Обычные собранные предметы пропадают; зеркала и выход остаются.
        if (o.collected && o.orderIndex == 0 && o.icon != ObjectIcon::Exit) continue;
        const float cx = o.tileX * kTilePx + kTilePx * 0.5f;
        const float cy = o.tileY * kTilePx + kTilePx * 0.5f;
        const float vx = cx - s.playerX;
        const float vy = cy - (s.playerY - 4.0f);
        const float dist = std::sqrt(vx * vx + vy * vy);
        if (dist > kInteractRadius) continue;
        const float dot = (vx * fx[s.facing] + vy * fy[s.facing]) / std::max(dist, 1.0f);
        const float score = dist - dot * 5.0f;
        if (score < bestScore) { bestScore = score; best = static_cast<int>(i); }
    }
    return best;
}

// Обновление кадра: движение героя, коллизии, анимации.
inline void Update(PuzzleState& s, float dt, bool windowFocused) {
    if (!s.active) return;
    s.clock += dt;
    s.fade = std::max(0.0f, s.fade - dt * 2.0f);
    s.moving = false;
    if (s.dialogOpen || !windowFocused) return;

    float dx = 0.0f, dy = 0.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left)) dx -= 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) dx += 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up)) dy -= 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)) dy += 1.0f;
    if (dx == 0.0f && dy == 0.0f) return;

    // Направление взгляда: если нажата одна ось — по ней; при диагонали сохраняем текущее, если оно подходит.
    if (dy == 0.0f) s.facing = dx < 0 ? 2 : 3;
    else if (dx == 0.0f) s.facing = dy < 0 ? 1 : 0;
    else {
        const bool facingMatches = (s.facing == 0 && dy > 0) || (s.facing == 1 && dy < 0) ||
                                   (s.facing == 2 && dx < 0) || (s.facing == 3 && dx > 0);
        if (!facingMatches) s.facing = dx < 0 ? 2 : 3;
    }

    const float len = std::sqrt(dx * dx + dy * dy);
    dx = dx / len * kWalkSpeed * dt;
    dy = dy / len * kWalkSpeed * dt;
    // Двигаемся по осям отдельно, чтобы скользить вдоль стен.
    if (!Blocked(s, s.playerX + dx, s.playerY)) s.playerX += dx;
    if (!Blocked(s, s.playerX, s.playerY + dy)) s.playerY += dy;
    s.moving = true;
    s.walkTimer += dt;
}

// Нажатие клавиши осмотра. Возвращает true, когда комната полностью завершена.
inline bool HandleInteract(PuzzleState& s) {
    if (!s.active) return false;
    if (s.dialogOpen) {
        s.dialogOpen = false;
        return s.readyToFinish;
    }
    const int idx = FindNearest(s);
    if (idx < 0) return false;
    PuzzleObject& o = s.objects[static_cast<std::size_t>(idx)];

    if (o.icon == ObjectIcon::Exit) {
        if (s.requiredCollected >= s.requiredTotal) {
            OpenDialog(s, o.name, o.inspectText);
            s.readyToFinish = true;
        } else {
            OpenDialog(s, "Ещё рано", "Нужно сначала найти все ключевые улики (" + std::to_string(s.requiredCollected) +
                                       " / " + std::to_string(s.requiredTotal) + ").");
        }
        return false;
    }

    if (o.orderIndex > 0) {                       // головоломка порядка
        if (o.collected) {
            OpenDialog(s, o.name, "Это воспоминание уже горит. Остальные зеркала всё ещё ждут.");
            return false;
        }
        if (o.orderIndex == s.nextOrderExpected) {
            o.collected = true;
            ++s.nextOrderExpected;
            ++s.requiredCollected;
            OpenDialog(s, o.name, o.inspectText);
        } else {
            int reset = 0;
            for (auto& other : s.objects)
                if (other.orderIndex > 0 && other.collected) { other.collected = false; ++reset; }
            s.requiredCollected -= reset;
            s.nextOrderExpected = 1;
            ++s.mistakes;
            OpenDialog(s, "Зеркало треснуло",
                       "Хронология нарушена! Все зеркала погасли. Попробуй снова. (Ошибок: " + std::to_string(s.mistakes) + ")");
        }
    } else {                                      // обычная улика / секрет
        if (!o.collected) {
            o.collected = true;
            if (o.required) ++s.requiredCollected; else ++s.optionalCollected;
        }
        OpenDialog(s, o.name, o.inspectText);
    }
    // Если выхода нет — комната завершается сама после сбора всех улик.
    if (!s.hasExit && s.requiredCollected >= s.requiredTotal) s.readyToFinish = true;
    return false;
}

// ---------------------------------------------------------------------------
//  Отрисовка
// ---------------------------------------------------------------------------
inline void DrawTxt(sf::RenderWindow& w, const sf::Font* f, const std::string& str, float x, float y,
                    unsigned size, sf::Color c, bool bold = false) {
    if (!f) return;
    sf::Text t(*f, sf::String::fromUtf8(str.begin(), str.end()), size);
    if (bold) t.setStyle(sf::Text::Bold);
    t.setPosition({std::round(x), std::round(y)});
    t.setFillColor(c);
    w.draw(t);
}
inline float TxtWidth(const sf::Font* f, const std::string& str, unsigned size, bool bold = false) {
    if (!f) return 0.0f;
    sf::Text t(*f, sf::String::fromUtf8(str.begin(), str.end()), size);
    if (bold) t.setStyle(sf::Text::Bold);
    return t.getLocalBounds().size.x;
}
inline void DrawBox(sf::RenderWindow& w, float x, float y, float bw, float bh, sf::Color fill, sf::Color outline, float thick = 2.0f) {
    sf::RectangleShape r(sf::Vector2f{bw, bh});
    r.setPosition({std::round(x), std::round(y)});
    r.setFillColor(fill);
    r.setOutlineColor(outline);
    r.setOutlineThickness(thick);
    w.draw(r);
}
// Перенос текста по словам с учётом ширины.
inline std::vector<std::string> WrapLines(const sf::Font* f, const std::string& text, unsigned size, float maxW) {
    std::vector<std::string> lines;
    if (!f) return lines;
    std::istringstream paragraphs(text);
    std::string para;
    while (std::getline(paragraphs, para)) {
        std::istringstream words(para);
        std::string word, line;
        while (words >> word) {
            const std::string cand = line.empty() ? word : line + " " + word;
            if (TxtWidth(f, cand, size) <= maxW || line.empty()) line = cand;
            else { lines.push_back(line); line = word; }
        }
        lines.push_back(line);
    }
    return lines;
}

// Отрисовать комнату целиком: фон, карта, объекты, герой, HUD, окно осмотра.
inline void Render(sf::RenderWindow& window, const sf::Font* font, PuzzleState& s, float W, float H) {
    if (!s.active || !s.vis) return;

    // --- Фон окна: тёмный градиент ---
    {
        sf::VertexArray bg(sf::PrimitiveType::TriangleStrip, 4);
        bg[0] = {{0.0f, 0.0f}, sf::Color(8, 9, 16)};
        bg[1] = {{W, 0.0f}, sf::Color(8, 9, 16)};
        bg[2] = {{0.0f, H}, sf::Color(20, 14, 30)};
        bg[3] = {{W, H}, sf::Color(20, 14, 30)};
        window.draw(bg);
    }

    // --- Масштабирование HUD под 720p/1080p/1440p/4K и целочисленный масштаб пиксельной карты ---
    const float ui = std::clamp(H / 720.0f, 0.85f, 2.5f);
    const float topBarH = std::round(56.0f * ui);
    const float botBarH = std::round(74.0f * ui);
    const float availW = W - std::round(48.0f * ui);
    const float availH = H - topBarH - botBarH - std::round(12.0f * ui);
    const float fit = std::min(availW / kNativeW, availH / kNativeH);
    const float sc = fit >= 1.0f ? std::floor(fit) : std::max(0.3f, fit);
    const float mapPxW = kNativeW * sc;
    const float mapPxH = kNativeH * sc;
    const float ox = std::round((W - mapPxW) * 0.5f);
    const float oy = std::round(topBarH + (H - topBarH - botBarH - mapPxH) * 0.5f);

    sf::RenderStates rs;
    rs.transform.translate({ox, oy});
    rs.transform.scale({sc, sc});

    DrawBox(window, ox - 6, oy - 6, mapPxW + 12, mapPxH + 12, sf::Color(8, 8, 14), s.accentColor, 2.0f);

    // --- Запечённая карта ---
    {
        sf::Sprite mapSpr(s.vis->map);
        window.draw(mapSpr, rs);
    }

    // --- Анимация дождя в окнах ---
    for (int ty = 0; ty < kMapH; ++ty)
        for (int tx = 0; tx < kMapW; ++tx) {
            if (s.tiles[static_cast<std::size_t>(ty * kMapW + tx)] != TileType::WindowRain) continue;
            for (int k = 0; k < 2; ++k) {
                const float ph = std::fmod(s.clock * (0.9f + 0.3f * k) + (Hash(tx, ty, k) % 100) / 100.0f, 1.0f);
                sf::RectangleShape streak(sf::Vector2f{1.0f, 3.0f});
                streak.setPosition({tx * 16.0f + 5.0f + k * 5.0f, ty * 16.0f + 2.0f + ph * 6.0f});
                streak.setFillColor(sf::Color(150, 190, 235, 170));
                window.draw(streak, rs);
            }
        }

    // --- Объекты ---
    const bool exitReady = s.requiredCollected >= s.requiredTotal;
    for (std::size_t i = 0; i < s.objects.size(); ++i) {
        const auto& o = s.objects[i];
        const bool isMirrorLike = o.orderIndex > 0;
        if (o.collected && !isMirrorLike && o.icon != ObjectIcon::Exit) continue;
        const float px = o.tileX * 16.0f;
        const float bob = o.icon == ObjectIcon::Exit ? 0.0f : std::sin(s.clock * 3.0f + static_cast<float>(i)) * 0.8f;
        // Мягкое пульсирующее свечение под предметом.
        const bool lit = o.collected && isMirrorLike;
        sf::CircleShape glow(9.0f, 24);
        glow.setOrigin({9.0f, 9.0f});
        glow.setPosition({px + 8.0f, o.tileY * 16.0f + 9.0f});
        const float pulse = 0.5f + 0.5f * std::sin(s.clock * 2.4f + static_cast<float>(i));
        sf::Color gc = lit ? sf::Color(120, 255, 170) : s.accentColor;
        gc.a = static_cast<std::uint8_t>(lit ? 90 : 34 + 40 * pulse);
        glow.setFillColor(gc);
        window.draw(glow, rs);
        std::size_t iconIdx = static_cast<std::size_t>(o.icon);
        if (o.icon == ObjectIcon::Exit && !exitReady) iconIdx = 8;
        sf::Sprite icon(s.vis->icons[iconIdx]);
        icon.setPosition({px, o.tileY * 16.0f + bob - (o.icon == ObjectIcon::Exit ? 0.0f : 1.0f)});
        window.draw(icon, rs);
    }

    // --- Герой ---
    {
        sf::CircleShape shadow(5.0f, 20);
        shadow.setOrigin({5.0f, 5.0f});
        shadow.setScale({1.0f, 0.4f});
        shadow.setPosition({s.playerX, s.playerY});
        shadow.setFillColor(sf::Color(0, 0, 0, 90));
        window.draw(shadow, rs);

        const int frame = s.moving ? (static_cast<int>(s.walkTimer * 8.0f) % 2) : 0;
        sf::Sprite hero(s.vis->player[static_cast<std::size_t>(s.facing * 2 + frame)]);
        hero.setPosition({std::round(s.playerX - 8.0f), std::round(s.playerY - 15.0f)});
        window.draw(hero, rs);
    }

    // --- Атмосфера: светлячки / стеклянная пыль ---
    if (s.ambient == Ambient::Fireflies) {
        for (int i = 0; i < 16; ++i) {
            const std::uint32_t h1 = Hash(i, 3, 11), h2 = Hash(i, 7, 13);
            const float x = 14.0f + (h1 % 210u) + std::sin(s.clock * 0.7f + i) * 10.0f;
            const float y = 12.0f + (h2 % 130u) + std::cos(s.clock * 0.5f + i * 1.7f) * 8.0f;
            const float a = 0.5f + 0.5f * std::sin(s.clock * 2.0f + i);
            sf::CircleShape halo(4.0f, 16);
            halo.setOrigin({4.0f, 4.0f});
            halo.setPosition({x, y});
            halo.setFillColor(sf::Color(150, 220, 255, static_cast<std::uint8_t>(28 + 36 * a)));
            window.draw(halo, rs);
            sf::RectangleShape dot(sf::Vector2f{1.0f, 1.0f});
            dot.setPosition({std::round(x), std::round(y)});
            dot.setFillColor(sf::Color(220, 245, 255, static_cast<std::uint8_t>(120 + 120 * a)));
            window.draw(dot, rs);
        }
    } else if (s.ambient == Ambient::Shards) {
        for (int i = 0; i < 12; ++i) {
            const std::uint32_t h1 = Hash(i, 5, 17);
            const float x = 10.0f + (h1 % 220u) + std::sin(s.clock * 0.6f + i) * 6.0f;
            const float y = std::fmod(static_cast<float>(Hash(i, 9, 19) % 160u) - s.clock * 5.0f + 320.0f, 160.0f);
            sf::RectangleShape sh(sf::Vector2f{2.0f, 4.0f});
            sh.setOrigin({1.0f, 2.0f});
            sh.setPosition({x, y});
            sh.setRotation(sf::degrees(30.0f + 20.0f * std::sin(s.clock + i)));
            sh.setFillColor(sf::Color(190, 220, 255, static_cast<std::uint8_t>(80 + 70 * std::sin(s.clock * 2.0f + i))));
            window.draw(sh, rs);
        }
    }

    // --- Цветовая дымка комнаты ---
    if (s.tint.a > 0) {
        sf::RectangleShape tintRect(sf::Vector2f{static_cast<float>(kNativeW), static_cast<float>(kNativeH)});
        tintRect.setFillColor(s.tint);
        window.draw(tintRect, rs);
    }
    if (s.fade > 0.0f) {
        sf::RectangleShape fadeRect(sf::Vector2f{static_cast<float>(kNativeW), static_cast<float>(kNativeH)});
        fadeRect.setFillColor(sf::Color(0, 0, 0, static_cast<std::uint8_t>(255.0f * std::min(1.0f, s.fade))));
        window.draw(fadeRect, rs);
    }

    // --- Подсказка [E] над ближайшим объектом ---
    if (!s.dialogOpen) {
        const int near = FindNearest(s);
        if (near >= 0) {
            const auto& o = s.objects[static_cast<std::size_t>(near)];
            const std::string label = "[E] " + o.name;
            const unsigned promptSz = static_cast<unsigned>(std::round(15.0f * ui));
            const float tw = TxtWidth(font, label, promptSz, true);
            const float padX = std::round(10.0f * ui);
            const float boxH = std::round(26.0f * ui);
            float bx = ox + (o.tileX * 16.0f + 8.0f) * sc - tw * 0.5f - padX;
            float by = oy + o.tileY * 16.0f * sc - std::round(34.0f * ui);
            bx = std::clamp(bx, 4.0f, W - tw - padX * 2.0f - 4.0f);
            by = std::max(by, 4.0f);
            DrawBox(window, bx, by, tw + padX * 2.0f, boxH, sf::Color(14, 14, 24, 235), s.accentColor, 2.0f);
            DrawTxt(window, font, label, bx + padX, by + std::round(3.0f * ui), promptSz, sf::Color(240, 244, 252), true);
        }
    }

    // --- HUD: заголовок и счётчики ---
    const unsigned titleSz = static_cast<unsigned>(std::round(22.0f * ui));
    const unsigned cntSz = static_cast<unsigned>(std::round(16.0f * ui));
    const unsigned hintSz = static_cast<unsigned>(std::round(15.0f * ui));
    DrawTxt(window, font, s.title, ox, std::round(16.0f * ui), titleSz, s.accentColor, true);
    std::string counters = "Улики: " + std::to_string(s.requiredCollected) + " / " + std::to_string(s.requiredTotal);
    if (s.optionalTotal > 0) counters += "    Секреты: " + std::to_string(s.optionalCollected);
    if (s.mistakes > 0) counters += "    Ошибки: " + std::to_string(s.mistakes);
    const float cw = TxtWidth(font, counters, cntSz, true);
    DrawTxt(window, font, counters, ox + mapPxW - cw, std::round(19.0f * ui), cntSz, sf::Color(222, 228, 240), true);

    // --- Нижняя подсказка управления ---
    const float hintY = oy + mapPxH + std::round(18.0f * ui);
    DrawTxt(window, font, "WASD / стрелки — идти    •    E / Пробел — осмотреть    •    N — Блокнот    •    ESC — меню",
            ox, hintY, hintSz, sf::Color(150, 158, 176));

    // --- Окно осмотра ---
    if (s.dialogOpen) {
        const float dlgW = mapPxW;
        const float dlgH = std::min(mapPxH * 0.58f, std::round(190.0f * ui));
        const float dx = ox;
        const float dy = oy + mapPxH - dlgH - std::round(10.0f * ui);
        const unsigned dlgTitleSz = static_cast<unsigned>(std::round(20.0f * ui));
        const unsigned bodySize = static_cast<unsigned>(std::round(16.0f * ui));
        const unsigned contSz = static_cast<unsigned>(std::round(14.0f * ui));
        const float lineStep = std::round(22.0f * ui);
        DrawBox(window, dx + 6, dy, dlgW - 12, dlgH, sf::Color(12, 12, 22, 242), s.accentColor, 2.0f);
        DrawTxt(window, font, s.dialogTitle, dx + std::round(24.0f * ui), dy + std::round(12.0f * ui), dlgTitleSz, s.accentColor, true);
        const float wrapW = dlgW - std::round(60.0f * ui);
        if (s.wrapSource != s.dialogBody || std::abs(s.wrapWidth - wrapW) > 0.5f || s.wrapSize != bodySize) {
            s.wrapCache = WrapLines(font, s.dialogBody, bodySize, wrapW);
            s.wrapSource = s.dialogBody;
            s.wrapWidth = wrapW;
            s.wrapSize = bodySize;
        }
        float ly = dy + std::round(46.0f * ui);
        for (const auto& l : s.wrapCache) {
            if (ly + lineStep > dy + dlgH - std::round(26.0f * ui)) break;
            DrawTxt(window, font, l, dx + std::round(24.0f * ui), ly, bodySize, sf::Color(232, 236, 246));
            ly += lineStep;
        }
        const bool blink = std::fmod(s.clock, 1.0f) < 0.6f;
        if (blink) {
            const std::string contLabel = "[E] продолжить";
            const float contW = TxtWidth(font, contLabel, contSz, true);
            DrawTxt(window, font, contLabel, dx + dlgW - contW - std::round(24.0f * ui), dy + dlgH - std::round(28.0f * ui), contSz, s.accentColor, true);
        }
    }
}

}  // namespace Puzzle2D
