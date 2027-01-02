#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <SFML/Window/Event.hpp>
#include <array>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#ifdef PlaySound
#undef PlaySound
#endif
#endif
#include "Puzzle2D.hpp"

// Преобразует UTF-8 строку из C# (LPUTF8Str) в std::filesystem::path через UTF-16 на Windows.
// Без этого std::filesystem::path(std::string) на Windows трактует байты как CP1251/ANSI,
// из-за чего пути с кириллицей (например, «D:\Новела на тест\...») не открываются.
static std::filesystem::path PathFromUtf8(const std::string &utf8)
{
#ifdef _WIN32
    if (utf8.empty())
        return {};
    const int wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (wideLen > 0) {
        std::wstring wide(static_cast<std::size_t>(wideLen), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), wideLen);
        return std::filesystem::path(std::move(wide));
    }
#endif
    return std::filesystem::path(utf8);
}

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

// Текущий экран нативного окна SFML: диалоги, Главное меню, Настройки или 2D-головоломка.
enum class ScreenMode
{
    Playing = 0,
    MainMenu = 1,
    Settings = 2,
    Puzzle2D = 3
};

// Тип атмосферных погодных частиц, отрисовываемых поверх сцены визуальной новеллы.
enum class WeatherType
{
    None = 0,
    Rain = 1,
    Fog = 2,
    Fireflies = 3,
    Shards = 4
};

// Одна частица погоды в нормализованных координатах [0..1] (независимо от размера окна).
struct WeatherParticle
{
    float x;
    float y;
    float vx;
    float vy;
    float size;
    float phase;
    float alpha;
};

struct MenuParticle
{
    float x;
    float y;
    float speedY;
    float radius;
    float phase;
    float alpha;
    bool isAccent;
};

static sf::RenderWindow *g_window = nullptr;
static sf::View g_uiView;
static sf::Vector2u g_uiViewSize{};
// Масштаб физического кадрового буфера относительно базовой высоты 720p (1.5 для 1080p, 2.0 для 1440p, 3.0 для 4K).
static float g_fbScale = 1.0f;
static float g_logicalWidth = 1280.0f;
static constexpr float LOGICAL_HEIGHT = 720.0f;
static unsigned int g_windowedWidth = 1280;
static unsigned int g_windowedHeight = 720;
static bool g_isFullscreen = false;
static unsigned int g_activeMsaaLevel = 0;
static std::string g_windowTitle = "Visual Novel";
static std::string g_menuTitle = "";
static std::string g_menuSubtitle = "";
static std::string g_menuFooter = "";
static std::optional<sf::Color> g_menuPanelColor;
static std::optional<sf::Color> g_menuAccentColor;
static std::optional<sf::Color> g_menuTitleColor;

static std::optional<sf::Font> g_font;
static std::optional<sf::Texture> g_bgTexture;
static std::optional<sf::Sprite> g_bgSprite;
// Предыдущий фон для плавного crossfade-перехода (0.35 сек) и кэш пути, чтобы не перечитывать файл каждый кадр.
static std::optional<sf::Texture> g_prevBgTexture;
static std::optional<sf::Sprite> g_prevBgSprite;
static std::string g_currentBgPath = "";
static float g_bgCrossfadeTimer = 0.0f;
static constexpr float BG_CROSSFADE_DURATION = 0.35f;

static std::optional<sf::Texture> g_charTexture;
static std::optional<sf::Sprite> g_charSprite;
// Второй персонаж на экране одновременно с основным + флаги затемнения неактивного собеседника.
static std::optional<sf::Texture> g_char2Texture;
static std::optional<sf::Sprite> g_char2Sprite;
static std::string g_currentChar2Path = "";
static float g_targetChar2X = 820.0f;
static float g_targetChar2Y = 90.0f;
static bool g_hasCharacter2 = false;
static bool g_char1Dimmed = false;
static bool g_char2Dimmed = false;

// Текущая погода и пул частиц погоды.
static WeatherType g_weatherType = WeatherType::None;
static std::vector<WeatherParticle> g_weatherParticles;

// Состояние активной 2D-головоломки (Omori-style) и экран возврата из Главного меню.
static Puzzle2D::PuzzleState g_puzzleState;
static ScreenMode g_menuReturnMode = ScreenMode::Playing;

static std::string g_dialogText = "";
static sf::String g_dialogUnicode;
static float g_revealedCharacters = 0.0f;
static float g_textRevealSpeed = 42.0f;
static std::string g_characterName = "";
static std::vector<std::string> g_choices;
static std::vector<std::string> g_dialogueHistory;
static std::vector<sf::String> g_cachedDialogueLines;
static bool g_dialogueWrapDirty = true;
static unsigned int g_cachedDialogueFontSize = 0;
static float g_cachedDialogueWidth = 0.0f;
static std::size_t g_cachedDialogueMaxLines = 0;
static int g_fontSize = 19;
static int g_uiState = 0;
static int g_saveMenuMode = 0;
static ScreenMode g_screenMode = ScreenMode::Playing;
static ScreenMode g_settingsReturnMode = ScreenMode::MainMenu;
static bool g_hasActiveGame = false;
static bool g_currentSceneSeen = false;
static bool g_currentSceneIsChoice = false;
static float g_skipAdvanceTimer = 0.0f;
static bool g_skipAdvanceRequested = false;
static float g_uiClockTime = 0.0f;
static float g_sceneFadeAlpha = 0.0f;
static int g_draggingSlider = -1;
static std::string g_pendingScreenshotPath;
static std::array<std::string, 6> g_saveSlotDescriptions;
static std::array<bool, 6> g_saveSlotExists{};
static std::vector<MenuParticle> g_menuParticles;

// Investigation Notebook (character cards with strikethrough facts) & Achievements
struct NotebookFact
{
    std::string text;
    bool crossed = false;
};

struct CharacterCard
{
    std::string name;
    std::vector<NotebookFact> facts;
};

struct AchievementEntry
{
    std::string id;
    std::string title;
    std::string description;
};

static std::vector<CharacterCard> g_notebookCards;
static bool g_notebookOpen = false;
static std::size_t g_selectedCardIndex = 0;

static std::vector<AchievementEntry> g_achievements;
static bool g_achievementsOpen = false;
static bool g_supportOpen = false;

static std::string g_toastTitle;
static std::string g_toastSubtitle;
static float g_toastTimer = 0.0f;
static bool g_toastIsAchievement = false;

static float g_targetCharX = 0.0f;
static float g_targetCharY = 0.0f;
static bool g_hasCharacter = false;

static float g_shakeTimer = 0.0f;
static float g_shakeDuration = 0.0f;
static float g_shakeIntensity = 0.0f;

static float g_flashTimer = 0.0f;
static float g_flashDuration = 0.0f;
static sf::Color g_flashColor = sf::Color::White;
static std::optional<sf::Color> g_customWindowBgColor;
static std::optional<sf::Color> g_customWindowAccentColor;

static std::string g_currentAnimType = "None";
static float g_animTimer = 0.0f;
static constexpr float ANIM_DURATION = 0.4f;

// Audio system
static std::unique_ptr<sf::Music> g_music;
static std::string g_lastError;

struct SoundInstance
{
    sf::SoundBuffer buffer;
    sf::Sound sound;

    explicit SoundInstance(const std::string &path) : sound(buffer)
    {
        if (!buffer.loadFromFile(PathFromUtf8(path)))
            throw std::runtime_error("Failed to load sound effect: " + path);
    }
};

static std::vector<std::unique_ptr<SoundInstance>> g_soundInstances;
static std::size_t g_nextSoundInstance = 0;
static constexpr std::size_t MAX_SOUND_INSTANCES = 16;
static float g_musicVolume = 100.0f;
static float g_sfxVolume = 100.0f;
static float g_fadeTimer = 0.0f;
static float g_fadeDuration = 0.0f;
static bool g_isFadingOut = false;

// Добавляет диагностическое сообщение в буфер ошибок, который периодически опрашивает C# сторона.
static void SetLastError(const std::string &message)
{
    if (!g_lastError.empty())
        g_lastError += '\n';
    g_lastError += message;
}

typedef void (*ChoiceCallbackFn)(int);
typedef void (*ClickCallbackFn)();
typedef void (*HotkeyCallbackFn)(int);
typedef void (*UiActionCallbackFn)(int);
// Колбэк завершения 2D-головоломки: передаёт (найденные секреты, количество ошибок порядка).
typedef void (*PuzzleCompletedCallbackFn)(int, int);
static ChoiceCallbackFn g_choiceCallback = nullptr;
static ClickCallbackFn g_clickCallback = nullptr;
static HotkeyCallbackFn g_hotkeyCallback = nullptr;
static UiActionCallbackFn g_uiActionCallback = nullptr;
static PuzzleCompletedCallbackFn g_puzzleCompletedCallback = nullptr;

struct UiRect
{
    float left;
    float top;
    float width;
    float height;

    bool contains(float x, float y) const
    {
        return x >= left && x <= left + width && y >= top && y <= top + height;
    }
};

struct ChoiceLayout
{
    UiRect bounds;
    std::vector<sf::String> lines;
};

static std::vector<ChoiceLayout> g_cachedChoiceLayouts;
static bool g_choicesLayoutDirty = true;
static float g_cachedChoiceWidth = 0.0f;
static float g_cachedChoiceDialogueTop = 0.0f;
static int g_cachedChoiceFontSize = 0;
static bool g_cachedChoiceHasName = false;

static constexpr int UI_HIDE_DIALOGUE = 1;
static constexpr int UI_AUTO_MODE = 2;
static constexpr int UI_SKIP_MODE = 4;
static constexpr int UI_HISTORY_OPEN = 8;

// Генерирует детерминированный пул плавающих светящихся частиц для фона Главного меню.
static void InitMenuParticles()
{
    g_menuParticles.clear();
    std::mt19937 rng(421337u);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    constexpr std::size_t count = 30;
    g_menuParticles.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        MenuParticle p;
        p.x = unit(rng);
        p.y = unit(rng);
        p.speedY = 0.015f + unit(rng) * 0.032f;
        p.radius = 1.8f + unit(rng) * 3.6f;
        p.phase = unit(rng) * 6.28318f;
        p.alpha = 0.16f + unit(rng) * 0.36f;
        p.isAccent = (i % 3 != 0);
        g_menuParticles.push_back(p);
    }
}

// Границы активного монитора (полные и рабочая область без панели задач) для безрамочного фуллскрина.
struct MonitorBounds
{
    int left = 0;
    int top = 0;
    unsigned int width = 1280;
    unsigned int height = 720;
    int workLeft = 0;
    int workTop = 0;
    unsigned int workWidth = 1280;
    unsigned int workHeight = 720;
};

static MonitorBounds GetCurrentMonitorBounds()
{
    MonitorBounds b{};
    const auto desktop = sf::VideoMode::getDesktopMode();
    b.width = b.workWidth = std::max(640u, desktop.size.x);
    b.height = b.workHeight = std::max(400u, desktop.size.y);
#ifdef _WIN32
    HMONITOR hMon = nullptr;
    if (g_window && g_window->isOpen()) {
        hMon = MonitorFromWindow(static_cast<HWND>(g_window->getNativeHandle()), MONITOR_DEFAULTTONEAREST);
    }
    if (!hMon) {
        hMon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    }
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (hMon && GetMonitorInfoW(hMon, &mi)) {
        b.left = mi.rcMonitor.left;
        b.top = mi.rcMonitor.top;
        b.width = static_cast<unsigned int>(std::max<long>(640, mi.rcMonitor.right - mi.rcMonitor.left));
        b.height = static_cast<unsigned int>(std::max<long>(400, mi.rcMonitor.bottom - mi.rcMonitor.top));
        b.workLeft = mi.rcWork.left;
        b.workTop = mi.rcWork.top;
        b.workWidth = static_cast<unsigned int>(std::max<long>(640, mi.rcWork.right - mi.rcWork.left));
        b.workHeight = static_cast<unsigned int>(std::max<long>(400, mi.rcWork.bottom - mi.rcWork.top));
    }
#endif
    return b;
}

// Доступные пресеты оконных разрешений (поддерживаются от 1280x720 и 1366x768 до 2560x1440 / 4K).
static std::vector<std::pair<unsigned int, unsigned int>> GetAvailableWindowResolutions()
{
    static constexpr std::array<std::pair<unsigned int, unsigned int>, 6> kPresets = {{
        {1280u, 720u},
        {1366u, 768u},
        {1600u, 900u},
        {1920u, 1080u},
        {2560u, 1440u},
        {3840u, 2160u}
    }};
    const MonitorBounds mon = GetCurrentMonitorBounds();
    std::vector<std::pair<unsigned int, unsigned int>> result;
    for (const auto &res : kPresets) {
        if (res.first <= mon.width && res.second <= mon.height)
            result.push_back(res);
    }
    if (result.empty())
        result.push_back({std::min(1280u, mon.workWidth), std::min(720u, mon.workHeight)});
    return result;
}

// Синхронизирует логический вид (высота всегда 720, ширина пропорциональна соотношению сторон монитора)
// и коэффициент g_fbScale для чёткого рендера шрифтов в нативном DPI на 720p/1080p/1440p/4K.
static void UpdateLogicalViewFromWindow()
{
    if (!g_window || !g_window->isOpen())
        return;
    const sf::Vector2u sz = g_window->getSize();
    if (sz.x == 0 || sz.y == 0)
        return;
    g_fbScale = std::clamp(static_cast<float>(sz.y) / LOGICAL_HEIGHT, 0.5f, 4.0f);
    const float aspect = static_cast<float>(sz.x) / static_cast<float>(sz.y);
    g_logicalWidth = std::max(960.0f, LOGICAL_HEIGHT * aspect);
    g_uiView.setSize({g_logicalWidth, LOGICAL_HEIGHT});
    g_uiView.setCenter({g_logicalWidth * 0.5f, LOGICAL_HEIGHT * 0.5f});
    g_uiViewSize = sz;
    g_dialogueWrapDirty = true;
    g_choicesLayoutDirty = true;
}

// Преобразует физические координаты мыши окна в логические координаты g_uiView (исключает смещение кликов в фуллскрине).
static sf::Vector2f MapMouseToUi(sf::Vector2i pixelPos)
{
    if (!g_window || !g_window->isOpen())
        return {0.0f, 0.0f};
    return g_window->mapPixelToCoords(pixelPos, g_uiView);
}

// Создаёт sf::Text, растеризованный в физическом разрешении экрана (1080p/1440p/4K) с обратным масштабом
// в логическую сетку 720p — текст остаётся идеально резким без «мыла» при любом разрешении.
static sf::Text MakeCrispText(const sf::Font &font, const sf::String &str, unsigned int logicalSize, bool bold = false)
{
    const float scale = std::clamp(g_fbScale, 0.5f, 4.0f);
    const unsigned int physSize = std::clamp(
        static_cast<unsigned int>(std::round(static_cast<float>(logicalSize) * scale)), 8u, 160u);
    sf::Text text(font, str, physSize);
    if (bold)
        text.setStyle(sf::Text::Bold);
    text.setScale({1.0f / scale, 1.0f / scale});
    return text;
}

// Создаёт или пересоздаёт окно SFML: безрамочный фуллскрин на всю площадь монитора (без багов Alt+Tab/DPI)
// либо центрированное окно выбранного разрешения с MSAA 4x и лимитом 60 FPS.
static void RecreateWindow(bool fullscreen)
{
    const MonitorBounds mon = GetCurrentMonitorBounds();
    g_isFullscreen = fullscreen;
    sf::ContextSettings ctx;
    ctx.antiAliasingLevel = 4;

    const sf::String title = sf::String::fromUtf8(g_windowTitle.begin(), g_windowTitle.end());
    if (!g_window)
        g_window = new sf::RenderWindow();

    if (fullscreen) {
        // Безрамочный полноэкранный режим (Borderless Fullscreen) идеально работает на 1366x768, 1920x1080, 2560x1440 и 4K.
        g_window->create(
            sf::VideoMode({mon.width, mon.height}),
            title,
            sf::Style::None,
            sf::State::Windowed,
            ctx);
        if (g_window->isOpen())
            g_window->setPosition({mon.left, mon.top});
    } else {
        const unsigned int targetW = std::min(std::max(640u, g_windowedWidth), mon.width);
        const unsigned int targetH = std::min(std::max(400u, g_windowedHeight), mon.height);
        g_window->create(
            sf::VideoMode({targetW, targetH}),
            title,
            sf::Style::Default,
            sf::State::Windowed,
            ctx);
        if (g_window->isOpen()) {
            const int posX = mon.workLeft + static_cast<int>(mon.workWidth > targetW ? (mon.workWidth - targetW) / 2u : 0u);
            const int posY = mon.workTop + static_cast<int>(mon.workHeight > targetH ? (mon.workHeight - targetH) / 2u : 0u);
            g_window->setPosition({posX, posY});
        }
    }

    g_window->setVisible(true);
    if (!g_window->isOpen()) {
        SetLastError("SFML could not create the game window.");
        return;
    }

    g_window->setVerticalSyncEnabled(false);
    g_window->setFramerateLimit(60);
    g_activeMsaaLevel = g_window->getSettings().antiAliasingLevel;
    UpdateLogicalViewFromWindow();
}

// Вычисляет центрированную область модальной панели слотов сохранения/загрузки.
static UiRect GetSaveSlotPanel(float width, float height)
{
    const float panelWidth = std::min(800.0f, width - 56.0f);
    const float panelHeight = std::min(486.0f, height - 56.0f);
    return {std::round((width - panelWidth) * 0.5f),
            std::round((height - panelHeight) * 0.5f),
            panelWidth, panelHeight};
}

// Возвращает прямоугольник отдельной карточки слота сохранения (сетка 2×3).
static UiRect GetSaveSlotBounds(const UiRect &panel, std::size_t slotIndex)
{
    const float gap = 14.0f;
    const float buttonWidth = (panel.width - 56.0f - gap) * 0.5f;
    const float left = panel.left + 28.0f + (slotIndex % 2) * (buttonWidth + gap);
    const float top = panel.top + 104.0f + (slotIndex / 2) * 100.0f;
    return {std::round(left), std::round(top), std::round(buttonWidth), 86.0f};
}

// Вычисляет центрированную область панели экрана Настроек.
static UiRect GetSettingsPanelBounds(float width, float height)
{
    const float panelWidth = std::min(740.0f, width - 56.0f);
    const float panelHeight = std::min(620.0f, height - 44.0f);
    return {std::round((width - panelWidth) * 0.5f),
            std::round((height - panelHeight) * 0.5f),
            panelWidth, panelHeight};
}

// Возвращает координаты дорожки i-го ползунка настроек (0=музыка, 1=SFX, 2=скорость, 3=шрифт).
static UiRect GetSettingsSliderTrack(const UiRect &panel, int index)
{
    const float left = panel.left + 260.0f;
    const float rightPadding = 110.0f;
    const float trackWidth = std::max(140.0f, panel.width - 260.0f - rightPadding);
    const float top = panel.top + 228.0f + static_cast<float>(index) * 54.0f;
    return {std::round(left), std::round(top), std::round(trackWidth), 8.0f};
}

// Измеряет ширину Unicode-строки в логических пикселях с учётом нативного DPI-масштаба g_fbScale.
static float MeasureText(const sf::Font &font, const sf::String &string, unsigned int size)
{
    const float scale = std::clamp(g_fbScale, 0.5f, 4.0f);
    sf::Text text = MakeCrispText(font, string, size, false);
    return text.getLocalBounds().size.x / scale;
}

// Разбивает длинную Unicode-строку по словам (и по символам для сверхдлинных слов)
// под максимальную ширину maxWidth и число строк maxLines, добавляя «…» при усечении.
static std::vector<sf::String> WrapText(const sf::String &text, const sf::Font &font,
                                       unsigned int characterSize, float maxWidth,
                                       std::size_t maxLines)
{
    std::vector<sf::String> lines;
    if (maxLines == 0) return lines;

    sf::String line;
    sf::String word;
    bool truncated = false;
    const auto flushWord = [&]() {
        if (word.isEmpty()) return;

        sf::String candidate = line;
        if (!candidate.isEmpty()) candidate += U' ';
        candidate += word;

        if (MeasureText(font, candidate, characterSize) <= maxWidth) {
            line = candidate;
            word.clear();
            return;
        }

        if (!line.isEmpty()) {
            lines.push_back(line);
            line.clear();
            if (lines.size() >= maxLines) {
                truncated = true;
                word.clear();
                return;
            }
        }

        for (std::size_t i = 0; i < word.getSize(); ++i) {
            sf::String fragment = line;
            fragment += word[i];
            if (!line.isEmpty() && MeasureText(font, fragment, characterSize) > maxWidth) {
                lines.push_back(line);
                line.clear();
                if (lines.size() >= maxLines) {
                    truncated = true;
                    break;
                }
            }
            line += word[i];
        }
        word.clear();
    };

    for (std::size_t i = 0; i < text.getSize(); ++i) {
        const char32_t character = text[i];
        if (character == U'\n' || character == U'\r') {
            flushWord();
            if (!truncated) {
                lines.push_back(line);
                line.clear();
                if (lines.size() >= maxLines && i + 1 < text.getSize()) truncated = true;
            }
        } else if (character == U' ' || character == U'\t') {
            flushWord();
        } else {
            word += character;
        }
        if (truncated) break;
    }
    if (!truncated) {
        flushWord();
        if (!line.isEmpty() || lines.empty()) lines.push_back(line);
        if (lines.size() > maxLines) {
            lines.resize(maxLines);
            truncated = true;
        }
    }

    if (truncated && !lines.empty()) {
        sf::String &lastLine = lines.back();
        const sf::String ellipsis(U"\u2026");
        while (!lastLine.isEmpty() &&
               MeasureText(font, lastLine + ellipsis, characterSize) > maxWidth) {
            lastLine.erase(lastLine.getSize() - 1);
        }
        lastLine += ellipsis;
    }
    return lines;
}

// Вычисляет область нижнего диалогового окна пропорционально размерам игрового экрана.
static UiRect GetDialogueBounds(float width, float height)
{
    const float margin = std::min(32.0f, width * 0.03f);
    const float panelHeight = std::min(228.0f, std::max(176.0f, height * 0.30f));
    return {std::round(margin),
            std::round(height - panelHeight - margin),
            std::round(width - margin * 2.0f),
            std::round(panelHeight)};
}

// Вычисляет прямоугольники 8 кнопок верхней панели инструментов (SAVE, LOAD, HISTORY, AUTO, HIDE UI, SKIP, NOTES, MENU).
static std::vector<UiRect> GetToolbarButtons(float width)
{
    constexpr float buttonWidth = 84.0f;
    constexpr float buttonGap = 7.0f;
    constexpr float buttonHeight = 36.0f;
    constexpr float rightMargin = 24.0f;
    constexpr std::size_t buttonCount = 8;
    const float totalWidth = static_cast<float>(buttonCount) * buttonWidth +
        static_cast<float>(buttonCount - 1) * buttonGap;
    const float left = std::max(16.0f, width - rightMargin - totalWidth);

    std::vector<UiRect> buttons;
    buttons.reserve(buttonCount);
    for (std::size_t index = 0; index < buttonCount; ++index)
        buttons.push_back({std::round(left + index * (buttonWidth + buttonGap)), 18.0f,
                           buttonWidth, buttonHeight});
    return buttons;
}

// Рисует прямоугольник с плавным вертикальным градиентом через TriangleStrip.
static void DrawVerticalGradient(sf::RenderWindow &window, const UiRect &bounds,
                                 sf::Color topColor, sf::Color bottomColor)
{
    sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
    quad[0] = {{bounds.left, bounds.top}, topColor};
    quad[1] = {{bounds.left + bounds.width, bounds.top}, topColor};
    quad[2] = {{bounds.left, bounds.top + bounds.height}, bottomColor};
    quad[3] = {{bounds.left + bounds.width, bounds.top + bounds.height}, bottomColor};
    window.draw(quad);
}

// Рисует прямоугольник с плавным горизонтальным градиентом через TriangleStrip.
static void DrawHorizontalGradient(sf::RenderWindow &window, const UiRect &bounds,
                                   sf::Color leftColor, sf::Color rightColor)
{
    sf::VertexArray quad(sf::PrimitiveType::TriangleStrip, 4);
    quad[0] = {{bounds.left, bounds.top}, leftColor};
    quad[1] = {{bounds.left, bounds.top + bounds.height}, leftColor};
    quad[2] = {{bounds.left + bounds.width, bounds.top}, rightColor};
    quad[3] = {{bounds.left + bounds.width, bounds.top + bounds.height}, rightColor};
    window.draw(quad);
}

// Выводит UTF-8 строку в нативном DPI с округлением координат (исключает «мыльный» текст).
static void DrawLabel(sf::RenderWindow &window, const std::string &label,
                      float x, float y, unsigned int size, sf::Color color,
                      bool bold = false)
{
    if (!g_font)
        return;

    sf::Text text = MakeCrispText(*g_font, sf::String::fromUtf8(label.begin(), label.end()), size, bold);
    text.setPosition({std::round(x), std::round(y)});
    text.setFillColor(color);
    window.draw(text);
}

// Рисует текстовую метку с мягкой отбрасываемой тенью для лучшей читаемости поверх фонов.
static void DrawShadowedLabel(sf::RenderWindow &window, const std::string &label,
                              float x, float y, unsigned int size, sf::Color color,
                              sf::Color shadowColor = sf::Color(0, 0, 0, 170),
                              float shadowOffset = 1.5f, bool bold = false)
{
    DrawLabel(window, label, x + shadowOffset, y + shadowOffset, size, shadowColor, bold);
    DrawLabel(window, label, x, y, size, color, bold);
}

// Строит выпуклый многоугольник прямоугольника со скруглёнными углами (4 дуги по cornerPoints вершин).
static sf::ConvexShape MakeRoundedRect(const UiRect &bounds, float radius, std::size_t cornerPoints = 8)
{
    const float clampedRadius = std::min(radius, std::min(bounds.width, bounds.height) * 0.5f);
    sf::ConvexShape shape(cornerPoints * 4);
    constexpr float pi = 3.14159265f;

    const std::array<sf::Vector2f, 4> centers = {{
        {bounds.left + bounds.width - clampedRadius, bounds.top + clampedRadius},
        {bounds.left + bounds.width - clampedRadius, bounds.top + bounds.height - clampedRadius},
        {bounds.left + clampedRadius, bounds.top + bounds.height - clampedRadius},
        {bounds.left + clampedRadius, bounds.top + clampedRadius}
    }};
    const std::array<float, 4> startAngles = { -pi * 0.5f, 0.0f, pi * 0.5f, pi };

    std::size_t pointIndex = 0;
    for (std::size_t corner = 0; corner < 4; ++corner) {
        for (std::size_t i = 0; i < cornerPoints; ++i) {
            const float t = cornerPoints > 1
                ? static_cast<float>(i) / static_cast<float>(cornerPoints - 1)
                : 0.0f;
            const float angle = startAngles[corner] + t * (pi * 0.5f);
            shape.setPoint(pointIndex++, {
                centers[corner].x + std::cos(angle) * clampedRadius,
                centers[corner].y + std::sin(angle) * clampedRadius
            });
        }
    }
    return shape;
}

// Рисует скруглённую UI-панель с опциональной тенью, заливкой и контурной рамкой.
static void DrawStyledPanel(sf::RenderWindow &window, const UiRect &bounds, float radius,
                            sf::Color fillColor, sf::Color outlineColor,
                            float outlineThickness = 2.0f, float shadowOffsetY = 6.0f)
{
    if (shadowOffsetY > 0.0f) {
        sf::ConvexShape shadow = MakeRoundedRect(
            {bounds.left - 1.5f, bounds.top + shadowOffsetY,
             bounds.width + 3.0f, bounds.height + 1.5f},
            radius + 1.5f);
        shadow.setFillColor(sf::Color(4, 4, 8, 56));
        window.draw(shadow);
    }

    sf::ConvexShape panel = MakeRoundedRect(bounds, radius);
    panel.setFillColor(fillColor);
    panel.setOutlineColor(outlineColor);
    panel.setOutlineThickness(outlineThickness);
    window.draw(panel);
}

// Рисует интерактивную кнопку с состояниями hover/active и центрированной UTF-8 подписью.
static void DrawButton(sf::RenderWindow &window, const UiRect &bounds,
                       const std::string &label, bool hovered, bool active,
                       sf::Color accentColor = sf::Color(204, 42, 62),
                       unsigned int fontSize = 13)
{
    const sf::Color fill = active
        ? sf::Color(accentColor.r, accentColor.g, accentColor.b, 238)
        : hovered ? sf::Color(48, 24, 32, 244)
                  : sf::Color(22, 24, 30, 226);
    const sf::Color outline = active
        ? sf::Color(246, 246, 250, 225)
        : hovered ? sf::Color(accentColor.r, accentColor.g, accentColor.b, 248)
                  : sf::Color(92, 97, 110, 195);
    DrawStyledPanel(window, bounds, 10.0f, fill, outline, hovered || active ? 2.0f : 1.5f, 3.0f);

    if (!label.empty() && g_font) {
        const float scale = std::clamp(g_fbScale, 0.5f, 4.0f);
        const sf::String text = sf::String::fromUtf8(label.begin(), label.end());
        sf::Text sfText = MakeCrispText(*g_font, text, fontSize, active || hovered);
        const sf::FloatRect localBounds = sfText.getLocalBounds();
        const float textW = localBounds.size.x / scale;
        const float textH = localBounds.size.y / scale;
        const float posOx = localBounds.position.x / scale;
        const float posOy = localBounds.position.y / scale;
        const float textX = bounds.left + (bounds.width - textW) * 0.5f - posOx;
        const float textY = bounds.top + (bounds.height - textH) * 0.5f - posOy;
        const sf::Color textColor = active
            ? sf::Color::White
            : hovered ? sf::Color(255, 236, 240)
                      : sf::Color(220, 224, 232);
        sfText.setPosition({std::round(textX), std::round(textY)});
        sfText.setFillColor(textColor);
        window.draw(sfText);
    }
}

// Отрисовывает ползунок настроек (подпись, дорожка, заполнение, ручка с тенью и текущее значение).
static void DrawSlider(sf::RenderWindow &window, const UiRect &track,
                       const std::string &label, const std::string &valueText,
                       float normalizedValue, sf::Color accentColor,
                       bool hovered, bool dragging, float labelLeft)
{
    const float clamped = std::clamp(normalizedValue, 0.0f, 1.0f);
    DrawLabel(window, label, labelLeft, track.top - 7.0f, 16, sf::Color(228, 232, 240));

    // Track background
    sf::ConvexShape trackBg = MakeRoundedRect(track, 4.0f, 8);
    trackBg.setFillColor(sf::Color(48, 52, 64, 235));
    window.draw(trackBg);

    // Filled track
    const float fillW = std::max(8.0f, track.width * clamped);
    sf::ConvexShape trackFill = MakeRoundedRect({track.left, track.top, fillW, track.height}, 4.0f, 8);
    trackFill.setFillColor(sf::Color(accentColor.r, accentColor.g, accentColor.b, 245));
    window.draw(trackFill);

    // Handle knob
    const float knobRadius = (hovered || dragging) ? 10.5f : 9.0f;
    const float knobCenterX = track.left + track.width * clamped;
    const float knobCenterY = track.top + track.height * 0.5f;

    sf::CircleShape knobShadow(knobRadius + 2.0f, 28);
    knobShadow.setOrigin({knobRadius + 2.0f, knobRadius + 2.0f});
    knobShadow.setPosition({knobCenterX, knobCenterY + 2.0f});
    knobShadow.setFillColor(sf::Color(0, 0, 0, 95));
    window.draw(knobShadow);

    sf::CircleShape knob(knobRadius, 28);
    knob.setOrigin({knobRadius, knobRadius});
    knob.setPosition({knobCenterX, knobCenterY});
    knob.setFillColor(dragging ? sf::Color::White : sf::Color(242, 244, 248));
    knob.setOutlineColor(sf::Color(accentColor.r, accentColor.g, accentColor.b, 250));
    knob.setOutlineThickness(2.5f);
    window.draw(knob);

    DrawLabel(window, valueText, track.left + track.width + 18.0f, track.top - 7.0f, 15,
              sf::Color(235, 92, 110), true);
}

// Вычисляет геометрию и перенос строк для кнопок выбора (до 4 штук) над диалоговым окном.
static std::vector<ChoiceLayout> GetChoiceLayouts(float width, const UiRect &dialogueBounds)
{
    std::vector<ChoiceLayout> layouts;
    if (g_choices.empty()) return layouts;

    constexpr float gap = 12.0f;
    constexpr float minTop = 74.0f;
    const float nameplateReserve = g_characterName.empty() ? 20.0f : 50.0f;
    const float maxBottom = std::max(minTop + 44.0f, dialogueBounds.top - nameplateReserve);
    const float availableHeight = std::max(44.0f, maxBottom - minTop);
    const float rowLimit = std::max(38.0f,
        (availableHeight - gap * static_cast<float>(g_choices.size() - 1)) /
        static_cast<float>(g_choices.size()));
    const float buttonWidth = std::min(720.0f, std::max(220.0f, width - 80.0f));
    const float buttonX = std::round((width - buttonWidth) * 0.5f);
    const unsigned int textSize = static_cast<unsigned int>(std::clamp(g_fontSize - 1, 13, 22));
    const float lineHeight = std::max(18.0f, static_cast<float>(textSize) * 1.35f);
    const std::size_t maxLines = static_cast<std::size_t>(
        std::max(1.0f, std::floor((rowLimit - 20.0f) / lineHeight)));

    float totalHeight = 0.0f;
    layouts.reserve(g_choices.size());
    for (const auto &choice : g_choices) {
        ChoiceLayout layout;
        if (g_font) {
            const sf::String text = sf::String::fromUtf8(choice.begin(), choice.end());
            layout.lines = WrapText(text, *g_font, textSize, buttonWidth - 60.0f, maxLines);
        }
        const float contentHeight = std::max(1.0f, static_cast<float>(layout.lines.size())) * lineHeight;
        const float buttonHeight = std::round(std::min(rowLimit, std::max(46.0f, contentHeight + 22.0f)));
        layout.bounds = {buttonX, 0.0f, std::round(buttonWidth), buttonHeight};
        totalHeight += buttonHeight;
        layouts.push_back(std::move(layout));
    }

    totalHeight += gap * static_cast<float>(layouts.size() - 1);
    float y = std::round(minTop + std::max(0.0f, (availableHeight - totalHeight) * 0.5f));
    for (auto &layout : layouts) {
        layout.bounds.top = std::round(y);
        y += layout.bounds.height + gap;
    }
    return layouts;
}

// Возвращает кэшированную раскладку кнопок выбора; пересчитывает её только при смене сцены, размера окна или шрифта.
static const std::vector<ChoiceLayout> &GetCachedChoiceLayouts(float width, const UiRect &dialogueBounds)
{
    const bool hasName = !g_characterName.empty();
    if (g_choicesLayoutDirty ||
        std::abs(g_cachedChoiceWidth - width) > 0.5f ||
        std::abs(g_cachedChoiceDialogueTop - dialogueBounds.top) > 0.5f ||
        g_cachedChoiceFontSize != g_fontSize ||
        g_cachedChoiceHasName != hasName)
    {
        g_cachedChoiceLayouts = GetChoiceLayouts(width, dialogueBounds);
        g_cachedChoiceWidth = width;
        g_cachedChoiceDialogueTop = dialogueBounds.top;
        g_cachedChoiceFontSize = g_fontSize;
        g_cachedChoiceHasName = hasName;
        g_choicesLayoutDirty = false;
    }
    return g_cachedChoiceLayouts;
}

struct MainMenuItem
{
    std::string label;
    int actionCode; // 11=Continue, 10=NewGame, 12=Load, 99=Settings, 13=Exit
    UiRect bounds;
};

// Формирует вертикальный список пунктов Главного меню с кодами действий для C# коллбэка.
static std::vector<MainMenuItem> GetMainMenuItems(float width, float height)
{
    std::vector<MainMenuItem> items;
    const float left = std::max(48.0f, width * 0.06f);
    const float buttonWidth = std::min(340.0f, width * 0.34f);
    const float buttonHeight = 46.0f;
    const float gap = 10.0f;

    std::vector<std::pair<std::string, int>> entries;
    if (g_hasActiveGame)
        entries.push_back({"ПРОДОЛЖИТЬ", 11});
    entries.push_back({"НОВАЯ ИГРА", 10});
    entries.push_back({"ЗАГРУЗИТЬ", 12});
    entries.push_back({"ДОСТИЖЕНИЯ", 98});
    entries.push_back({"НАСТРОЙКИ", 99});
    entries.push_back({"ПОДДЕРЖАТЬ АВТОРОВ", 97});
    entries.push_back({"ВЫХОД", 13});

    const float startY = std::round(std::max(196.0f, height * 0.31f));
    for (std::size_t i = 0; i < entries.size(); ++i) {
        MainMenuItem item;
        item.label = entries[i].first;
        item.actionCode = entries[i].second;
        item.bounds = {
            std::round(left),
            std::round(startY + static_cast<float>(i) * (buttonHeight + gap)),
            std::round(buttonWidth),
            buttonHeight
        };
        items.push_back(std::move(item));
    }
    return items;
}

// Разбирает HEX-строку формата #RRGGBB или #RRGGBBAA в цвет sf::Color; возвращает false при ошибке.
static bool TryParseHexColor(const char *hex, sf::Color &outColor)
{
    if (!hex) return false;
    std::string s(hex);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(0, 1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    if (!s.empty() && s[0] == '#') s.erase(0, 1);
    if (s.length() != 6 && s.length() != 8) return false;

    try {
        unsigned int r = std::stoul(s.substr(0, 2), nullptr, 16);
        unsigned int g = std::stoul(s.substr(2, 2), nullptr, 16);
        unsigned int b = std::stoul(s.substr(4, 2), nullptr, 16);
        unsigned int a = s.length() == 8 ? std::stoul(s.substr(6, 2), nullptr, 16) : 255u;
        outColor = sf::Color(static_cast<std::uint8_t>(r),
                             static_cast<std::uint8_t>(g),
                             static_cast<std::uint8_t>(b),
                             static_cast<std::uint8_t>(a));
        return true;
    } catch (...) {
        return false;
    }
}

// Преобразует HEX-строку в sf::Color (возвращает белый цвет при некорректном входе).
static sf::Color HexToColor(const char *hex)
{
    sf::Color parsed = sf::Color::White;
    TryParseHexColor(hex, parsed);
    return parsed;
}

// Инициализирует пул частиц атмосферной погоды для выбранного эффекта.
static void InitWeatherParticles(WeatherType type)
{
    g_weatherType = type;
    g_weatherParticles.clear();
    if (type == WeatherType::None)
        return;

    std::mt19937 rng(type == WeatherType::Rain ? 101u : (type == WeatherType::Fog ? 202u : 303u));
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    const std::size_t count = (type == WeatherType::Rain) ? 75u : (type == WeatherType::Fog ? 18u : 34u);
    g_weatherParticles.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        WeatherParticle p{};
        p.x = unit(rng);
        p.y = unit(rng);
        p.phase = unit(rng) * 6.28318f;
        if (type == WeatherType::Rain) {
            p.vx = -0.14f - unit(rng) * 0.05f;
            p.vy = 1.05f + unit(rng) * 0.55f;
            p.size = 14.0f + unit(rng) * 14.0f;
            p.alpha = 0.25f + unit(rng) * 0.35f;
        } else if (type == WeatherType::Fog) {
            p.vx = 0.015f + unit(rng) * 0.025f;
            p.vy = 0.0f;
            p.size = 140.0f + unit(rng) * 140.0f;
            p.alpha = 0.05f + unit(rng) * 0.07f;
        } else if (type == WeatherType::Fireflies) {
            p.vx = (unit(rng) - 0.5f) * 0.03f;
            p.vy = -0.015f - unit(rng) * 0.025f;
            p.size = 2.2f + unit(rng) * 2.8f;
            p.alpha = 0.35f + unit(rng) * 0.45f;
        } else { // Shards
            p.vx = (unit(rng) - 0.5f) * 0.02f;
            p.vy = -0.022f - unit(rng) * 0.032f;
            p.size = 5.0f + unit(rng) * 7.0f;
            p.alpha = 0.28f + unit(rng) * 0.42f;
        }
        g_weatherParticles.push_back(p);
    }
}

// Отрисовывает активный погодный слой поверх фона и персонажей, но под диалоговым окном.
static void RenderWeather(sf::RenderWindow &window, float width, float height)
{
    if (g_weatherType == WeatherType::None || g_weatherParticles.empty())
        return;

    if (g_weatherType == WeatherType::Rain) {
        for (const auto &p : g_weatherParticles) {
            sf::RectangleShape drop({1.6f, p.size});
            drop.setPosition({p.x * width, p.y * height});
            drop.setRotation(sf::degrees(12.0f));
            drop.setFillColor(sf::Color(175, 205, 238, static_cast<std::uint8_t>(255.0f * p.alpha)));
            window.draw(drop);
        }
    } else if (g_weatherType == WeatherType::Fog) {
        for (const auto &p : g_weatherParticles) {
            sf::CircleShape cloud(p.size, 24);
            cloud.setOrigin({p.size, p.size});
            cloud.setScale({1.9f, 0.72f});
            cloud.setPosition({p.x * width, (0.35f + p.y * 0.65f) * height});
            cloud.setFillColor(sf::Color(190, 206, 224, static_cast<std::uint8_t>(255.0f * p.alpha)));
            window.draw(cloud);
        }
    } else if (g_weatherType == WeatherType::Fireflies) {
        for (const auto &p : g_weatherParticles) {
            const float pulse = 0.55f + 0.45f * std::sin(g_uiClockTime * 2.8f + p.phase);
            const float px = p.x * width + std::sin(g_uiClockTime * 1.1f + p.phase) * 18.0f;
            const float py = p.y * height;
            const auto coreA = static_cast<std::uint8_t>(255.0f * p.alpha * pulse);

            sf::CircleShape halo(p.size * 3.0f, 16);
            halo.setOrigin({p.size * 3.0f, p.size * 3.0f});
            halo.setPosition({px, py});
            halo.setFillColor(sf::Color(125, 205, 255, static_cast<std::uint8_t>(coreA * 0.28f)));
            window.draw(halo);

            sf::CircleShape core(p.size, 14);
            core.setOrigin({p.size, p.size});
            core.setPosition({px, py});
            core.setFillColor(sf::Color(215, 245, 255, coreA));
            window.draw(core);
        }
    } else if (g_weatherType == WeatherType::Shards) {
        for (const auto &p : g_weatherParticles) {
            const float pulse = 0.65f + 0.35f * std::sin(g_uiClockTime * 2.2f + p.phase);
            const float px = p.x * width + std::sin(g_uiClockTime * 0.9f + p.phase) * 14.0f;
            const float py = p.y * height;
            sf::ConvexShape shard(4);
            shard.setPoint(0, {0.0f, -p.size});
            shard.setPoint(1, {p.size * 0.52f, 0.0f});
            shard.setPoint(2, {0.0f, p.size});
            shard.setPoint(3, {-p.size * 0.52f, 0.0f});
            shard.setPosition({px, py});
            shard.setRotation(sf::degrees(std::sin(g_uiClockTime * 0.8f + p.phase) * 35.0f));
            shard.setFillColor(sf::Color(198, 214, 255, static_cast<std::uint8_t>(255.0f * p.alpha * pulse)));
            shard.setOutlineColor(sf::Color(245, 230, 255, static_cast<std::uint8_t>(210.0f * p.alpha * pulse)));
            shard.setOutlineThickness(1.0f);
            window.draw(shard);
        }
    }
}

// Обновляет все таймеры эффектов (тряска, вспышка, анимации, crossfade фонов, погода, тост, затухание музыки).
static void UpdateVFX(float dt)
{
    const float safeDt = std::max(0.0f, dt);
    if (g_shakeTimer > 0.0f) {
        g_shakeTimer -= safeDt;
        if (g_shakeTimer < 0.0f) g_shakeTimer = 0.0f;
    }
    if (g_flashTimer > 0.0f) {
        g_flashTimer -= safeDt;
        if (g_flashTimer < 0.0f) g_flashTimer = 0.0f;
    }
    if (g_animTimer < ANIM_DURATION) {
        g_animTimer += safeDt;
        if (g_animTimer > ANIM_DURATION) g_animTimer = ANIM_DURATION;
    }
    if (g_sceneFadeAlpha > 0.0f) {
        g_sceneFadeAlpha = std::max(0.0f, g_sceneFadeAlpha - safeDt * 2.8f);
    }
    if (g_bgCrossfadeTimer > 0.0f) {
        g_bgCrossfadeTimer = std::max(0.0f, g_bgCrossfadeTimer - safeDt);
        if (g_bgCrossfadeTimer <= 0.0f) {
            g_prevBgSprite.reset();
            g_prevBgTexture.reset();
        }
    }
    if (g_toastTimer > 0.0f) {
        g_toastTimer = std::max(0.0f, g_toastTimer - safeDt);
    }

    // Движение фоновых частиц Главного меню.
    for (auto &p : g_menuParticles) {
        p.y -= p.speedY * safeDt;
        if (p.y < -0.05f)
            p.y = 1.05f;
    }

    // Движение частиц активной погоды (зацикливаем по границам экрана [0..1]).
    for (auto &p : g_weatherParticles) {
        p.x += p.vx * safeDt;
        p.y += p.vy * safeDt;
        if (p.x < -0.15f) p.x += 1.3f;
        if (p.x > 1.15f) p.x -= 1.3f;
        if (p.y < -0.1f) p.y += 1.2f;
        if (p.y > 1.1f) p.y -= 1.2f;
    }

    // Плавное затухание фоновой музыки.
    if (g_isFadingOut && g_fadeTimer > 0.0f) {
        g_fadeTimer -= safeDt;
        if (g_fadeTimer <= 0.0f) {
            if (g_music)
                g_music->stop();
            g_isFadingOut = false;
        } else if (g_music && g_fadeDuration > 0.0f) {
            float currentVol = g_musicVolume * (g_fadeTimer / g_fadeDuration);
            g_music->setVolume(currentVol);
        }
    }
}

// Отрисовывает основного и (при наличии) второго персонажа с центрированием 16:9-сцены
// (чтобы на 1920x1080, 2560x1440, 4K, 16:10 и 21:9 персонажи никогда не улетали в угол).
static void RenderCharacter(sf::RenderWindow &window, float targetX, float targetY, float logicalWidth)
{
    const float stageOffsetX = (logicalWidth - 1280.0f) * 0.5f;

    // Сначала рисуем второго (фонового) персонажа, чтобы активный говорящий всегда был чуть впереди.
    if (g_hasCharacter2 && g_char2Sprite) {
        g_char2Sprite->setPosition({std::round(g_targetChar2X + stageOffsetX), std::round(g_targetChar2Y)});
        g_char2Sprite->setColor(g_char2Dimmed ? sf::Color(158, 162, 178, 255) : sf::Color::White);
        window.draw(*g_char2Sprite);
    }

    if (!g_hasCharacter || !g_charSprite) return;

    float progress = (ANIM_DURATION > 0.0f) ? (g_animTimer / ANIM_DURATION) : 1.0f;
    progress = std::clamp(progress, 0.0f, 1.0f);
    // Квадратичный ease-out делает появление персонажа плавным без резкого рывка в конце.
    const float eased = 1.0f - (1.0f - progress) * (1.0f - progress);

    float currentX = targetX + stageOffsetX;
    float currentY = targetY;
    std::uint8_t alpha = 255;

    if (g_currentAnimType == "FadeIn") {
        alpha = static_cast<std::uint8_t>(255 * eased);
    } else if (g_currentAnimType == "SlideLeft") {
        float offset = (1.0f - eased) * 150.0f;
        currentX = targetX + offset;
        alpha = static_cast<std::uint8_t>(255 * eased);
    } else if (g_currentAnimType == "SlideRight") {
        float offset = (1.0f - eased) * 150.0f;
        currentX = targetX - offset;
        alpha = static_cast<std::uint8_t>(255 * eased);
    } else if (g_currentAnimType == "Bounce") {
        float bounceOffset = std::sin(progress * 3.14159f) * 30.0f;
        currentY = targetY - bounceOffset;
    }

    g_charSprite->setPosition({std::round(currentX), std::round(currentY)});
    const sf::Color tint = g_char1Dimmed ? sf::Color(158, 162, 178, alpha) : sf::Color(255, 255, 255, alpha);
    g_charSprite->setColor(tint);
    window.draw(*g_charSprite);
}

// Полный сброс состояния текущей игровой сессии при инициализации или закрытии движка.
static void ResetRuntimeSessionState()
{
    g_dialogText.clear();
    g_dialogUnicode.clear();
    g_revealedCharacters = 0.0f;
    g_characterName.clear();
    g_choices.clear();
    g_dialogueHistory.clear();

    g_bgSprite.reset();
    g_bgTexture.reset();
    g_prevBgSprite.reset();
    g_prevBgTexture.reset();
    g_currentBgPath.clear();
    g_bgCrossfadeTimer = 0.0f;

    g_charSprite.reset();
    g_charTexture.reset();
    g_targetCharX = 0.0f;
    g_targetCharY = 0.0f;
    g_hasCharacter = false;
    g_char2Sprite.reset();
    g_char2Texture.reset();
    g_currentChar2Path.clear();
    g_hasCharacter2 = false;
    g_char1Dimmed = false;
    g_char2Dimmed = false;

    g_weatherType = WeatherType::None;
    g_weatherParticles.clear();
    Puzzle2D::Reset(g_puzzleState);
    g_menuReturnMode = ScreenMode::Playing;

    g_shakeTimer = 0.0f;
    g_shakeDuration = 0.0f;
    g_shakeIntensity = 0.0f;
    g_flashTimer = 0.0f;
    g_flashDuration = 0.0f;
    g_flashColor = sf::Color::White;
    g_customWindowBgColor.reset();
    g_customWindowAccentColor.reset();
    g_menuTitle.clear();
    g_menuSubtitle.clear();
    g_menuFooter.clear();
    g_menuPanelColor.reset();
    g_menuAccentColor.reset();
    g_menuTitleColor.reset();
    g_currentAnimType = "None";
    g_animTimer = 0.0f;

    g_saveMenuMode = 0;
    g_screenMode = ScreenMode::Playing;
    g_settingsReturnMode = ScreenMode::MainMenu;
    g_hasActiveGame = false;
    g_currentSceneSeen = false;
    g_currentSceneIsChoice = false;
    g_skipAdvanceTimer = 0.0f;
    g_skipAdvanceRequested = false;
    g_uiClockTime = 0.0f;
    g_sceneFadeAlpha = 0.0f;
    g_draggingSlider = -1;
    g_pendingScreenshotPath.clear();

    g_isFadingOut = false;
    g_fadeTimer = 0.0f;
    g_fadeDuration = 0.0f;

    g_notebookCards.clear();
    g_notebookOpen = false;
    g_selectedCardIndex = 0;
    g_achievementsOpen = false;
    g_supportOpen = false;
    g_toastTimer = 0.0f;
    g_toastTitle.clear();
    g_toastSubtitle.clear();
}

// Преобразует координату X курсора на дорожке ползунка настроек в значение громкости, скорости печати или шрифта.
static void ApplySliderValue(int sliderIndex, float mouseX, const UiRect &panel)
{
    const UiRect track = GetSettingsSliderTrack(panel, sliderIndex);
    const float t = std::clamp((mouseX - track.left) / std::max(1.0f, track.width), 0.0f, 1.0f);
    switch (sliderIndex) {
        case 0: // Music volume 0..100
            g_musicVolume = std::round(t * 100.0f);
            if (g_music && !g_isFadingOut)
                g_music->setVolume(g_musicVolume);
            break;
        case 1: // SFX volume 0..100
            g_sfxVolume = std::round(t * 100.0f);
            for (const auto &instance : g_soundInstances)
                instance->sound.setVolume(g_sfxVolume);
            break;
        case 2: // Text reveal speed: 0 (instant at right end) or 15..120
            if (t >= 0.98f) {
                g_textRevealSpeed = 0.0f;
                g_revealedCharacters = static_cast<float>(g_dialogUnicode.getSize());
            } else {
                g_textRevealSpeed = std::round(15.0f + t * 105.0f);
            }
            break;
        case 3: // Font size 14..26
            g_fontSize = static_cast<int>(std::round(14.0f + t * 12.0f));
            break;
        default:
            break;
    }
}

// Рисует фон в режиме aspect-fill (cover) с поддержкой плавного crossfade-перехода между локациями.
static void DrawBackgroundCover(sf::RenderWindow &window, float width, float height)
{
    auto drawCover = [&](sf::Sprite &spr, const sf::Texture &tex, std::uint8_t alpha) {
        const sf::Vector2u texSize = tex.getSize();
        if (texSize.x > 0 && texSize.y > 0) {
            const float scale = std::max(width / static_cast<float>(texSize.x),
                                         height / static_cast<float>(texSize.y));
            spr.setScale({scale, scale});
            const float drawW = static_cast<float>(texSize.x) * scale;
            const float drawH = static_cast<float>(texSize.y) * scale;
            spr.setPosition({(width - drawW) * 0.5f, (height - drawH) * 0.5f});
        }
        spr.setColor(sf::Color(255, 255, 255, alpha));
        window.draw(spr);
    };

    if (g_bgCrossfadeTimer > 0.0f && g_prevBgSprite && g_prevBgTexture) {
        drawCover(*g_prevBgSprite, *g_prevBgTexture, 255);
        if (g_bgSprite && g_bgTexture) {
            const float t = 1.0f - std::clamp(g_bgCrossfadeTimer / BG_CROSSFADE_DURATION, 0.0f, 1.0f);
            drawCover(*g_bgSprite, *g_bgTexture, static_cast<std::uint8_t>(255.0f * t));
        }
    } else if (g_bgSprite && g_bgTexture) {
        drawCover(*g_bgSprite, *g_bgTexture, 255);
    } else {
        DrawVerticalGradient(window, {0.0f, 0.0f, width, height},
                             sf::Color(15, 16, 22),
                             sf::Color(32, 16, 24));
    }
}

// Отрисовывает Главное меню: фон, кинематографические градиенты, частицы, кастомный заголовок, пункты меню и подпись.
static void RenderMainMenu(sf::RenderWindow &window, float width, float height,
                           float mouseX, float mouseY, sf::Color defaultAccent)
{
    const sf::Color accentColor = g_menuAccentColor.value_or(defaultAccent);
    const sf::Color panelBase = g_menuPanelColor.value_or(sf::Color(18, 20, 26, 212));
    const std::uint8_t panelAlpha = g_menuPanelColor.has_value()
        ? (panelBase.a == 255 ? 220 : panelBase.a)
        : 212;
    const sf::Color titleColor = g_menuTitleColor.value_or(sf::Color(246, 247, 250));

    DrawBackgroundCover(window, width, height);

    // Rich dark cinematic overlay gradients
    DrawHorizontalGradient(window, {0.0f, 0.0f, width * 0.62f, height},
                           sf::Color(10, 11, 15, 232),
                           sf::Color(10, 11, 15, 45));
    DrawVerticalGradient(window, {0.0f, 0.0f, width, height * 0.35f},
                         sf::Color(8, 8, 12, 150),
                         sf::Color(8, 8, 12, 0));
    DrawVerticalGradient(window, {0.0f, height * 0.65f, width, height * 0.35f},
                         sf::Color(8, 8, 12, 0),
                         sf::Color(8, 8, 12, 195));

    // Soft floating atmospheric particles (anti-aliased circles + outer glow)
    for (const auto &p : g_menuParticles) {
        const float px = p.x * width + std::sin(g_uiClockTime * 0.8f + p.phase) * 18.0f;
        const float py = p.y * height;
        const float pulse = 0.72f + 0.28f * std::sin(g_uiClockTime * 1.9f + p.phase);
        const std::uint8_t coreAlpha = static_cast<std::uint8_t>(255.0f * p.alpha * pulse);
        const std::uint8_t glowAlpha = static_cast<std::uint8_t>(coreAlpha * 0.28f);
        const sf::Color base = p.isAccent ? accentColor : sf::Color(225, 228, 238);

        sf::CircleShape glow(p.radius * 2.6f, 24);
        glow.setOrigin({p.radius * 2.6f, p.radius * 2.6f});
        glow.setPosition({px, py});
        glow.setFillColor(sf::Color(base.r, base.g, base.b, glowAlpha));
        window.draw(glow);

        sf::CircleShape core(p.radius, 20);
        core.setOrigin({p.radius, p.radius});
        core.setPosition({px, py});
        core.setFillColor(sf::Color(base.r, base.g, base.b, coreAlpha));
        window.draw(core);
    }

    // Left vertical accent bar
    const float accentBarX = std::max(28.0f, width * 0.038f);
    sf::RectangleShape sideLine({3.0f, height - 96.0f});
    sideLine.setPosition({std::round(accentBarX), 48.0f});
    sideLine.setFillColor(sf::Color(accentColor.r, accentColor.g, accentColor.b, 210));
    window.draw(sideLine);

    // Custom Game Title & optional Subtitle
    const float titleX = std::max(48.0f, width * 0.06f);
    const float titleY = std::round(std::max(64.0f, height * 0.11f));
    const std::string displayTitle = g_menuTitle.empty() ? g_windowTitle : g_menuTitle;
    if (!displayTitle.empty()) {
        DrawShadowedLabel(window, displayTitle, titleX, titleY, 40,
                          titleColor, sf::Color(0, 0, 0, 200), 2.5f, true);

        sf::RectangleShape titleUnderline({std::min(280.0f, width * 0.26f), 3.0f});
        titleUnderline.setPosition({std::round(titleX), std::round(titleY + 56.0f)});
        titleUnderline.setFillColor(sf::Color(accentColor.r, accentColor.g, accentColor.b, 240));
        window.draw(titleUnderline);
    }

    if (!g_menuSubtitle.empty()) {
        DrawLabel(window, g_menuSubtitle, titleX, titleY + 68.0f, 14,
                  sf::Color(186, 192, 206));
    }

    // Menu buttons
    const auto items = GetMainMenuItems(width, height);
    for (const auto &item : items) {
        const bool hovered = (g_saveMenuMode == 0) && item.bounds.contains(mouseX, mouseY);
        const UiRect drawBounds = hovered
            ? UiRect{item.bounds.left + 10.0f, item.bounds.top, item.bounds.width, item.bounds.height}
            : item.bounds;

        const sf::Color hoverFill(
            static_cast<std::uint8_t>(std::min(255, (static_cast<int>(panelBase.r) * 2 + static_cast<int>(accentColor.r)) / 3)),
            static_cast<std::uint8_t>(std::min(255, (static_cast<int>(panelBase.g) * 2 + static_cast<int>(accentColor.g)) / 3)),
            static_cast<std::uint8_t>(std::min(255, (static_cast<int>(panelBase.b) * 2 + static_cast<int>(accentColor.b)) / 3)),
            242);
        const sf::Color fill = hovered
            ? hoverFill
            : sf::Color(panelBase.r, panelBase.g, panelBase.b, panelAlpha);
        const sf::Color outline = hovered
            ? sf::Color(accentColor.r, accentColor.g, accentColor.b, 250)
            : sf::Color(92, 97, 110, 155);
        DrawStyledPanel(window, drawBounds, 11.0f, fill, outline, hovered ? 2.2f : 1.5f, 4.0f);

        // Left accent indicator strip
        sf::ConvexShape strip = MakeRoundedRect(
            {drawBounds.left + 8.0f, drawBounds.top + 10.0f, 4.0f, drawBounds.height - 20.0f}, 2.0f, 6);
        strip.setFillColor(hovered
            ? sf::Color(accentColor.r, accentColor.g, accentColor.b, 255)
            : sf::Color(accentColor.r, accentColor.g, accentColor.b, 120));
        window.draw(strip);

        DrawShadowedLabel(window, item.label, drawBounds.left + 26.0f, drawBounds.top + 15.0f, 17,
                          hovered ? sf::Color::White : sf::Color(224, 228, 236),
                          sf::Color(0, 0, 0, 160), 1.0f, hovered);
    }

    // Optional bottom footer (hidden when empty)
    if (!g_menuFooter.empty()) {
        DrawLabel(window, g_menuFooter, titleX, height - 38.0f, 13, sf::Color(156, 162, 176));
    }
}

// Отрисовывает экран Настроек: выбор оконного/полноэкранного режима, 4 ползунка, живое превью шрифта и кнопки сброса.
static void RenderSettingsScreen(sf::RenderWindow &window, float width, float height,
                                 float mouseX, float mouseY, sf::Color accentColor)
{
    DrawBackgroundCover(window, width, height);

    sf::RectangleShape backdrop({width, height});
    backdrop.setFillColor(sf::Color(8, 9, 13, 210));
    window.draw(backdrop);

    const UiRect panel = GetSettingsPanelBounds(width, height);
    DrawStyledPanel(window, panel, 16.0f,
                    sf::Color(19, 21, 27, 248),
                    sf::Color(accentColor.r, accentColor.g, accentColor.b, 235),
                    2.2f, 8.0f);
    DrawStyledPanel(window,
                    {panel.left + 6.0f, panel.top + 6.0f, panel.width - 12.0f, panel.height - 12.0f},
                    12.0f,
                    sf::Color(255, 255, 255, 0),
                    sf::Color(255, 255, 255, 28),
                    1.0f, 0.0f);

    DrawShadowedLabel(window, "НАСТРОЙКИ", panel.left + 32.0f, panel.top + 22.0f, 26,
                      sf::Color(246, 247, 250), sf::Color(0, 0, 0, 180), 1.5f, true);
    DrawLabel(window, "F11 / Alt+Enter — полный экран  |  ESC — назад",
              panel.left + 32.0f, panel.top + 56.0f, 13, sf::Color(152, 158, 172));

    // Кнопки режима экрана: Оконный / Полный экран (без рамок)
    const float labelLeft = panel.left + 32.0f;
    const float modeY = panel.top + 98.0f;
    DrawLabel(window, "Режим экрана", labelLeft, modeY + 9.0f, 16, sf::Color(228, 232, 240));
    const UiRect windowedBtn{panel.left + 260.0f, modeY, 176.0f, 38.0f};
    const UiRect fullscreenBtn{panel.left + 448.0f, modeY, 176.0f, 38.0f};
    DrawButton(window, windowedBtn, "Оконный", windowedBtn.contains(mouseX, mouseY), !g_isFullscreen, accentColor, 13);
    DrawButton(window, fullscreenBtn, "Полный экран", fullscreenBtn.contains(mouseX, mouseY), g_isFullscreen, accentColor, 13);

    // Выбор разрешения окна (1280x720, 1366x768, 1600x900, 1920x1080, 2560x1440, 4K)
    const float resY = panel.top + 148.0f;
    DrawLabel(window, "Разрешение", labelLeft, resY + 9.0f, 16, sf::Color(228, 232, 240));
    const UiRect resPrevBtn{panel.left + 260.0f, resY, 44.0f, 38.0f};
    const UiRect resBox{panel.left + 312.0f, resY, 260.0f, 38.0f};
    const UiRect resNextBtn{panel.left + 580.0f, resY, 44.0f, 38.0f};
    const sf::Vector2u curWinSz = g_window ? g_window->getSize() : sf::Vector2u{g_windowedWidth, g_windowedHeight};
    const std::string resLabel = g_isFullscreen
        ? ("Нативное (" + std::to_string(curWinSz.x) + "×" + std::to_string(curWinSz.y) + ")")
        : (std::to_string(curWinSz.x) + " × " + std::to_string(curWinSz.y));
    DrawButton(window, resPrevBtn, "<", resPrevBtn.contains(mouseX, mouseY), false, accentColor, 15);
    DrawStyledPanel(window, resBox, 10.0f, sf::Color(16, 18, 25, 235), sf::Color(86, 92, 108, 180), 1.4f, 0.0f);
    DrawButton(window, resBox, resLabel, false, false, accentColor, 14);
    DrawButton(window, resNextBtn, ">", resNextBtn.contains(mouseX, mouseY), false, accentColor, 15);

    // 4 Sliders
    const float musicNorm = g_musicVolume / 100.0f;
    const float sfxNorm = g_sfxVolume / 100.0f;
    const float speedNorm = (g_textRevealSpeed <= 0.0f)
        ? 1.0f
        : std::clamp((g_textRevealSpeed - 15.0f) / 105.0f, 0.0f, 0.97f);
    const float fontNorm = std::clamp((static_cast<float>(g_fontSize) - 14.0f) / 12.0f, 0.0f, 1.0f);

    const std::string speedLabel = (g_textRevealSpeed <= 0.0f)
        ? "Мгновенно"
        : std::to_string(static_cast<int>(std::round(g_textRevealSpeed))) + " зн/с";

    const std::array<std::string, 4> sliderLabels = {
        "Громкость музыки",
        "Громкость эффектов",
        "Скорость текста",
        "Размер шрифта"
    };
    const std::array<std::string, 4> sliderValues = {
        std::to_string(static_cast<int>(std::round(g_musicVolume))) + "%",
        std::to_string(static_cast<int>(std::round(g_sfxVolume))) + "%",
        speedLabel,
        std::to_string(g_fontSize) + " px"
    };
    const std::array<float, 4> sliderNorms = {musicNorm, sfxNorm, speedNorm, fontNorm};

    for (int i = 0; i < 4; ++i) {
        const UiRect track = GetSettingsSliderTrack(panel, i);
        const UiRect hitArea{track.left - 12.0f, track.top - 14.0f, track.width + 24.0f, track.height + 28.0f};
        DrawSlider(window, track, sliderLabels[i], sliderValues[i], sliderNorms[i],
                   accentColor, hitArea.contains(mouseX, mouseY), g_draggingSlider == i, labelLeft);
    }

    // Live typography preview box
    const UiRect previewBox{panel.left + 32.0f, panel.top + 456.0f, panel.width - 64.0f, 64.0f};
    DrawStyledPanel(window, previewBox, 10.0f,
                    sf::Color(14, 15, 20, 235),
                    sf::Color(76, 80, 94, 175),
                    1.2f, 0.0f);
    DrawLabel(window, "Пример текста: «Каждая история начинается с первого выбора.»",
              previewBox.left + 18.0f,
              previewBox.top + (previewBox.height - static_cast<float>(g_fontSize)) * 0.44f,
              static_cast<unsigned int>(std::clamp(g_fontSize, 14, 24)),
              sf::Color(236, 238, 244));

    // Bottom buttons: Reset & Back + MSAA/Resolution badge
    std::string qualityText = std::to_string(curWinSz.x) + "×" + std::to_string(curWinSz.y) +
        (g_activeMsaaLevel > 0
            ? "  •  MSAA " + std::to_string(g_activeMsaaLevel) + "x + Mipmaps"
            : "  •  Mipmaps + Smooth");
    DrawLabel(window, qualityText, panel.left + 32.0f, panel.top + panel.height - 46.0f, 12,
              sf::Color(142, 148, 162));

    const UiRect resetBtn{panel.left + panel.width - 284.0f, panel.top + panel.height - 58.0f, 124.0f, 40.0f};
    const UiRect backBtn{panel.left + panel.width - 148.0f, panel.top + panel.height - 58.0f, 116.0f, 40.0f};
    DrawButton(window, resetBtn, "Сбросить", resetBtn.contains(mouseX, mouseY), false, accentColor, 13);
    DrawButton(window, backBtn, "Назад", backBtn.contains(mouseX, mouseY), true, accentColor, 13);
}

// Экспорт DLL: инициализирует окно SFML, сбрасывает состояние сессии и подбирает плавный системный шрифт (Segoe UI / Arial).
EXPORT void InitEngine(int width, int height, const char *title, const char *basePath)
{
    ResetRuntimeSessionState();
    g_lastError.clear();
    if (g_window) {
        delete g_window;
        g_window = nullptr;
    }

    g_windowedWidth = width > 0 ? static_cast<unsigned int>(width) : 1280u;
    g_windowedHeight = height > 0 ? static_cast<unsigned int>(height) : 720u;
    g_windowTitle = title && title[0] != '\0' ? title : "MyGameNovella Engine";
    InitMenuParticles();
    RecreateWindow(false);

    // Подбираем плавный системный или встроенный шрифт (Windows: Segoe UI / Arial, Linux: DejaVu / Noto / Liberation).
    std::string base = basePath ? basePath : "";
    if (!base.empty() && base.back() != '/' && base.back() != '\\')
        base.push_back('/');
    const std::vector<std::string> fontCandidates = {
#ifdef _WIN32
        base + "segoeui.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        base + "arial.ttf",
        "C:/Windows/Fonts/arial.ttf"
#else
        base + "DejaVuSans.ttf",
        base + "arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf"
#endif
    };

    g_font.emplace();
    bool loadedFont = false;
    for (const auto &candidate : fontCandidates) {
        if (g_font->openFromFile(PathFromUtf8(candidate))) {
            g_font->setSmooth(true);
            loadedFont = true;
            break;
        }
    }
    if (!loadedFont) {
        std::cerr << "[C++ Engine] Error: Failed to load game font." << std::endl;
        g_font.reset();
        SetLastError("Failed to load the game font from the package or system fallback fonts.");
    }
}

// Экспорт DLL: останавливает все звуки/музыку, закрывает окно SFML и очищает глобальные ресурсы.
EXPORT void ShutdownEngine()
{
    if (g_music) {
        g_music->stop();
        g_music.reset();
    }
    for (const auto &instance : g_soundInstances)
        instance->sound.stop();
    g_soundInstances.clear();
    g_nextSoundInstance = 0;
    if (g_window) {
        g_window->close();
        delete g_window;
        g_window = nullptr;
    }
    ResetRuntimeSessionState();
}

// Обновляет фон (с кэшированием пути и плавным crossfade), текст реплики, имя и спрайт основного персонажа.
EXPORT void UpdateScene(const char *bgPath, const char *text, const char *charName,
                        const char *charSpritePath, float charX, float charY)
{
    const std::string newBgPath = (bgPath && bgPath[0] != '\0') ? std::string(bgPath) : std::string();
    if (newBgPath != g_currentBgPath) {
        // Переносим старый фон в буфер crossfade, чтобы переключение локаций было мягким.
        if (g_bgTexture && g_bgSprite) {
            g_prevBgTexture = std::move(g_bgTexture);
            g_prevBgSprite.emplace(*g_prevBgTexture);
            g_bgCrossfadeTimer = BG_CROSSFADE_DURATION;
        }
        g_currentBgPath = newBgPath;
        if (!newBgPath.empty()) {
            g_bgTexture.emplace();
            if (g_bgTexture->loadFromFile(PathFromUtf8(newBgPath))) {
                g_bgTexture->setSmooth(true);
                (void)g_bgTexture->generateMipmap();
                g_bgSprite.emplace(*g_bgTexture);
            } else {
                g_bgSprite.reset();
                g_currentBgPath.clear();
                SetLastError(std::string("Failed to load background image: ") + newBgPath);
            }
        } else {
            g_bgSprite.reset();
            g_bgTexture.reset();
        }
    }

    g_dialogText = text ? text : "";
    g_dialogUnicode = sf::String::fromUtf8(g_dialogText.begin(), g_dialogText.end());
    g_revealedCharacters = g_textRevealSpeed <= 0.0f
        ? static_cast<float>(g_dialogUnicode.getSize())
        : 0.0f;
    g_characterName = charName ? charName : "";
    g_skipAdvanceTimer = 0.0f;
    g_skipAdvanceRequested = false;
    g_dialogueWrapDirty = true;
    g_choicesLayoutDirty = true;

    if (charSpritePath && charSpritePath[0] != '\0') {
        g_charTexture.emplace();
        if (g_charTexture->loadFromFile(PathFromUtf8(charSpritePath))) {
            g_charTexture->setSmooth(true);
            (void)g_charTexture->generateMipmap();
            g_charSprite.emplace(*g_charTexture);
            g_targetCharX = charX;
            g_targetCharY = charY;
            g_hasCharacter = true;
        } else {
            g_hasCharacter = false;
            g_charSprite.reset();
            SetLastError(std::string("Failed to load character sprite: ") + charSpritePath);
        }
    } else {
        g_hasCharacter = false;
        g_charSprite.reset();
    }
}

// Задаёт второго персонажа на экране и управляет лёгким затемнением неактивного собеседника.
EXPORT void SetSecondaryCharacter(const char *spritePath, float x, float y,
                                  bool primaryDimmed, bool secondaryDimmed)
{
    g_char1Dimmed = primaryDimmed;
    g_char2Dimmed = secondaryDimmed;
    const std::string newPath = (spritePath && spritePath[0] != '\0') ? std::string(spritePath) : std::string();
    if (newPath.empty()) {
        g_hasCharacter2 = false;
        g_char2Sprite.reset();
        g_char2Texture.reset();
        g_currentChar2Path.clear();
        return;
    }

    g_targetChar2X = x;
    g_targetChar2Y = y;
    if (newPath == g_currentChar2Path && g_char2Sprite) {
        g_hasCharacter2 = true;
        return;
    }

    g_char2Texture.emplace();
    if (g_char2Texture->loadFromFile(PathFromUtf8(newPath))) {
        g_char2Texture->setSmooth(true);
        (void)g_char2Texture->generateMipmap();
        g_char2Sprite.emplace(*g_char2Texture);
        g_currentChar2Path = newPath;
        g_hasCharacter2 = true;
    } else {
        g_hasCharacter2 = false;
        g_char2Sprite.reset();
        g_currentChar2Path.clear();
        SetLastError(std::string("Failed to load secondary character sprite: ") + newPath);
    }
}

// Включает погодный эффект поверх сцены: None, Rain, Fog, Fireflies или Shards.
EXPORT void SetWeather(const char *weatherName)
{
    std::string w = weatherName ? weatherName : "";
    for (auto &ch : w) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (w == "rain") InitWeatherParticles(WeatherType::Rain);
    else if (w == "fog") InitWeatherParticles(WeatherType::Fog);
    else if (w == "fireflies") InitWeatherParticles(WeatherType::Fireflies);
    else if (w == "shards") InitWeatherParticles(WeatherType::Shards);
    else InitWeatherParticles(WeatherType::None);
}

// Показывает универсальное всплывающее уведомление в правом верхнем углу экрана.
EXPORT void ShowToast(const char *title, const char *subtitle, bool isGold)
{
    if (!title || title[0] == '\0')
        return;
    g_toastTitle = title;
    g_toastSubtitle = subtitle ? subtitle : "";
    g_toastTimer = 3.8f;
    g_toastIsAchievement = isGold;
}

// Регистрирует обработчик завершения 2D-головоломки на стороне C#.
EXPORT void RegisterPuzzleCompletedCallback(PuzzleCompletedCallbackFn callback)
{
    g_puzzleCompletedCallback = callback;
}

// Запускает 2D пиксельную комнату исследования/головоломки (Omori-style).
EXPORT void StartPuzzle2D(const char *presetOrConfig, const char *title, const char *accentHex)
{
    const std::string spec = (presetOrConfig && presetOrConfig[0] != '\0') ? presetOrConfig : "yuna_room";
    const std::string roomTitle = (title && title[0] != '\0') ? title : "";
    const sf::Color accent = (accentHex && accentHex[0] != '\0')
        ? Puzzle2D::ParseHex(accentHex, sf::Color(46, 158, 122))
        : sf::Color(46, 158, 122);
    Puzzle2D::Start(g_puzzleState, spec, roomTitle, accent);
    g_notebookOpen = false;
    g_saveMenuMode = 0;
    g_hasActiveGame = true;
    g_menuReturnMode = ScreenMode::Puzzle2D;
    g_screenMode = ScreenMode::Puzzle2D;
}

// Принудительно завершает 2D-режим и возвращает окно в обычный режим новеллы.
EXPORT void StopPuzzle2D()
{
    Puzzle2D::Reset(g_puzzleState);
    if (g_screenMode == ScreenMode::Puzzle2D)
        g_screenMode = ScreenMode::Playing;
    g_menuReturnMode = ScreenMode::Playing;
}

// Экспорт DLL: передаёт флаги «сцена уже прочитана» (для Skip) и «это узел выбора» (пауза авточтения).
EXPORT void SetPlaybackState(bool sceneSeen, bool isChoice)
{
    g_currentSceneSeen = sceneSeen;
    g_currentSceneIsChoice = isChoice;
    g_skipAdvanceTimer = 0.0f;
    g_skipAdvanceRequested = false;
}

// Экспорт DLL: применяет битовую маску флагов интерфейса (HideUI=1, Auto=2, Skip=4, History=8).
EXPORT void SetGameUiState(int state)
{
    g_uiState = state;
    if ((g_uiState & UI_SKIP_MODE) == 0)
        g_skipAdvanceRequested = false;
}

// Экспорт DLL: открывает/закрывает модальное окно слотов (0 — закрыто, 1 — сохранение, 2 — загрузка).
EXPORT void SetSaveMenuState(int mode)
{
    g_saveMenuMode = std::clamp(mode, 0, 2);
    if (g_saveMenuMode != 0)
        g_uiState &= ~UI_HISTORY_OPEN;
}

// Экспорт DLL: обновляет текст и признак занятости одного слота сохранения (0..5).
EXPORT void SetSaveSlotInfo(int slotIndex, const char *description, bool exists)
{
    if (slotIndex < 0 || slotIndex >= static_cast<int>(g_saveSlotDescriptions.size()))
        return;
    g_saveSlotDescriptions[static_cast<std::size_t>(slotIndex)] =
        description ? description : "";
    g_saveSlotExists[static_cast<std::size_t>(slotIndex)] = exists;
}

// Экспорт DLL: показывает Главное меню или плавно возвращает игрока к игровому экрану.
EXPORT void SetMainMenuVisible(bool visible)
{
    g_draggingSlider = -1;
    if (visible) {
        g_screenMode = ScreenMode::MainMenu;
        g_saveMenuMode = 0;
        g_uiState &= ~UI_HISTORY_OPEN;
    } else {
        g_hasActiveGame = true;
        g_screenMode = ScreenMode::Playing;
        g_sceneFadeAlpha = 0.85f;
    }
}

// Экспорт DLL: открывает экран Настроек (запоминая, откуда пришли) или закрывает его.
EXPORT void SetSettingsVisible(bool visible)
{
    g_draggingSlider = -1;
    if (visible) {
        if (g_screenMode != ScreenMode::Settings)
            g_settingsReturnMode = g_screenMode;
        g_screenMode = ScreenMode::Settings;
    } else {
        g_screenMode = g_settingsReturnMode;
    }
}

// Экспорт DLL: задаёт заголовок новеллы для Главного меню.
EXPORT void SetGameTitle(const char *title)
{
    g_menuTitle = (title && title[0] != '\0') ? title : "";
}

// Экспорт DLL: полностью настраивает тексты (заголовок, подзаголовок, подпись) и HEX-палитру Главного меню.
EXPORT void SetMainMenuStyle(const char *title, const char *subtitle, const char *footer,
                             const char *panelHex, const char *accentHex, const char *titleHex)
{
    g_menuTitle = (title && title[0] != '\0') ? title : "";
    g_menuSubtitle = (subtitle && subtitle[0] != '\0') ? subtitle : "";
    g_menuFooter = (footer && footer[0] != '\0') ? footer : "";

    sf::Color parsed;
    if (TryParseHexColor(panelHex, parsed))
        g_menuPanelColor = parsed;
    else
        g_menuPanelColor.reset();

    if (TryParseHexColor(accentHex, parsed))
        g_menuAccentColor = parsed;
    else
        g_menuAccentColor.reset();

    if (TryParseHexColor(titleHex, parsed))
        g_menuTitleColor = parsed;
    else
        g_menuTitleColor.reset();
}

// Экспорт DLL: устанавливает громкость звуковых эффектов (0..100%) для всех активных каналов SFX.
EXPORT void SetSfxVolume(float volume)
{
    g_sfxVolume = std::clamp(volume, 0.0f, 100.0f);
    for (const auto &instance : g_soundInstances)
        instance->sound.setVolume(g_sfxVolume);
}

// Экспорт DLL: переключает оконный и полноэкранный режим с пересозданием окна SFML.
EXPORT void SetDisplayMode(bool fullscreen)
{
    if (g_window && g_isFullscreen != fullscreen)
        RecreateWindow(fullscreen);
}

// Экспорты DLL: регистрация C# делегатов для событий UI, выбора ответа, клика по диалогу и горячих клавиш.
EXPORT void RegisterUiActionCallback(UiActionCallbackFn callback) { g_uiActionCallback = callback; }
EXPORT void RegisterChoiceCallback(ChoiceCallbackFn callback) { g_choiceCallback = callback; }
EXPORT void RegisterClickCallback(ClickCallbackFn callback) { g_clickCallback = callback; }
EXPORT void RegisterHotkeyCallback(HotkeyCallbackFn callback) { g_hotkeyCallback = callback; }

// Экспорт DLL: добавляет реплику в журнал истории диалогов (хранит последние 250 записей).
EXPORT void AddDialogueHistory(const char *speaker, const char *text)
{
    const std::string entry = std::string(speaker ? speaker : "") + '\n' +
        (text ? text : "");
    g_dialogueHistory.push_back(entry);
    constexpr std::size_t MAX_HISTORY_ENTRIES = 250;
    if (g_dialogueHistory.size() > MAX_HISTORY_ENTRIES)
        g_dialogueHistory.erase(g_dialogueHistory.begin());
}

// Экспорт DLL: добавляет факт в карточку персонажа в Блокноте расследования и показывает уведомление.
EXPORT void AddNotebookNote(const char *characterName, const char *factText)
{
    if (!characterName || characterName[0] == '\0' || !factText || factText[0] == '\0')
        return;
    const std::string name(characterName);
    const std::string fact(factText);

    CharacterCard *card = nullptr;
    for (auto &c : g_notebookCards) {
        if (c.name == name) {
            card = &c;
            break;
        }
    }
    if (!card) {
        g_notebookCards.push_back({name, {}});
        card = &g_notebookCards.back();
    }
    for (const auto &existing : card->facts) {
        if (existing.text == fact)
            return;
    }
    card->facts.push_back({fact, false});
    g_toastTitle = "БЛОКНОТ ОБНОВЛЁН: " + name;
    g_toastSubtitle = fact;
    g_toastTimer = 3.6f;
    g_toastIsAchievement = false;
}

// Экспорт DLL: помечает указанный факт (по точному совпадению или подстроке) красным зачёркиванием.
EXPORT void CrossNotebookNote(const char *characterName, const char *factText)
{
    if (!characterName || characterName[0] == '\0' || !factText || factText[0] == '\0')
        return;
    const std::string name(characterName);
    const std::string needle(factText);

    for (auto &c : g_notebookCards) {
        if (c.name != name) continue;
        for (auto &f : c.facts) {
            if (!f.crossed && (f.text == needle || f.text.find(needle) != std::string::npos)) {
                f.crossed = true;
                g_toastTitle = "ФАКТ ПЕРЕЧЁРКНУТ: " + name;
                g_toastSubtitle = f.text;
                g_toastTimer = 3.8f;
                g_toastIsAchievement = false;
                return;
            }
        }
    }
}

// Экспорт DLL: очищает все карточки Блокнота расследования (при старте новой игры или загрузке).
EXPORT void ClearNotebook()
{
    g_notebookCards.clear();
    g_notebookOpen = false;
    g_selectedCardIndex = 0;
}

// Экспорт DLL: тихо восстанавливает запись Блокнота из слота сохранения (без всплывающего тоста).
EXPORT void RestoreNotebookNote(const char *characterName, const char *factText, bool crossed)
{
    if (!characterName || characterName[0] == '\0' || !factText || factText[0] == '\0')
        return;
    const std::string name(characterName);
    const std::string fact(factText);

    CharacterCard *card = nullptr;
    for (auto &c : g_notebookCards) {
        if (c.name == name) {
            card = &c;
            break;
        }
    }
    if (!card) {
        g_notebookCards.push_back({name, {}});
        card = &g_notebookCards.back();
    }
    for (auto &existing : card->facts) {
        if (existing.text == fact) {
            existing.crossed = crossed;
            return;
        }
    }
    card->facts.push_back({fact, crossed});
}

// Экспорт DLL: открывает внутриигровое достижение (с дедупликацией по ID) и выводит золотой баннер.
EXPORT void UnlockAchievement(const char *id, const char *title, const char *description)
{
    if (!id || id[0] == '\0' || !title || title[0] == '\0')
        return;
    const std::string achId(id);
    for (const auto &a : g_achievements) {
        if (a.id == achId)
            return;
    }
    const std::string achTitle(title);
    const std::string achDesc(description ? description : "");
    g_achievements.push_back({achId, achTitle, achDesc});
    g_toastTitle = "ДОСТИЖЕНИЕ: " + achTitle;
    g_toastSubtitle = achDesc;
    g_toastTimer = 4.4f;
    g_toastIsAchievement = true;
}

// Экспорт DLL: тихо загружает ранее открытое достижение с диска при запуске игры.
EXPORT void LoadAchievementSilent(const char *id, const char *title, const char *description)
{
    if (!id || id[0] == '\0' || !title || title[0] == '\0')
        return;
    const std::string achId(id);
    for (const auto &a : g_achievements) {
        if (a.id == achId)
            return;
    }
    g_achievements.push_back({achId, std::string(title), std::string(description ? description : "")});
}

// Экспорт DLL: обновляет до 4 текстов кнопок выбора и помечает кэш раскладки как устаревший.
EXPORT void UpdateChoices(const char *c1, const char *c2, const char *c3, const char *c4)
{
    g_choices.clear();
    if (c1 && c1[0] != '\0') g_choices.push_back(c1);
    if (c2 && c2[0] != '\0') g_choices.push_back(c2);
    if (c3 && c3[0] != '\0') g_choices.push_back(c3);
    if (c4 && c4[0] != '\0') g_choices.push_back(c4);
    g_choicesLayoutDirty = true;
}

// Экспорт DLL: запускает затухающую тряску камеры (не влияет на стабильность UI).
EXPORT void ShakeScreen(float duration, float intensity)
{
    g_shakeDuration = duration;
    g_shakeTimer = duration;
    g_shakeIntensity = intensity;
}

// Экспорт DLL: запускает полноэкранную цветовую вспышку формата #RRGGBB.
EXPORT void FlashScreen(const char *hexColor, float duration)
{
    g_flashColor = HexToColor(hexColor);
    g_flashDuration = duration;
    g_flashTimer = duration;
}

// Экспорт DLL: задаёт тип анимации появления основного спрайта и сбрасывает таймер анимации.
EXPORT void SetCharacterAnimation(const char *animType)
{
    g_currentAnimType = animType ? animType : "None";
    g_animTimer = 0.0f;
}

// Экспорт DLL: задаёт индивидуальные цвета окна и акцента сцены (для цветового кодирования миров).
EXPORT void SetWindowColors(const char *bgHex, const char *accentHex)
{
    sf::Color parsedBg;
    if (TryParseHexColor(bgHex, parsedBg))
        g_customWindowBgColor = parsedBg;
    else
        g_customWindowBgColor.reset();

    sf::Color parsedAccent;
    if (TryParseHexColor(accentHex, parsedAccent))
        g_customWindowAccentColor = parsedAccent;
    else
        g_customWindowAccentColor.reset();
}

// Экспорт DLL: планирует сохранение PNG-скриншота в конце отрисовки текущего кадра.
EXPORT void CaptureScreenshot(const char *filePath)
{
    if (filePath && filePath[0] != '\0')
        g_pendingScreenshotPath = filePath;
}

// Экспорт DLL: изменяет размер шрифта диалогов (12..32 px) и сбрасывает кэш переноса строк.
EXPORT void SetFontSize(int size)
{
    if (size > 0) {
        g_fontSize = std::clamp(size, 12, 32);
        g_dialogueWrapDirty = true;
        g_choicesLayoutDirty = true;
    }
}

// Экспорт DLL: задаёт скорость печатной машинки (символов в секунду; 0 — мгновенный вывод).
EXPORT void SetTextRevealSpeed(float charactersPerSecond)
{
    if (!std::isfinite(charactersPerSecond) || charactersPerSecond < 0.0f) {
        SetLastError("Text reveal speed must be a finite non-negative number.");
        return;
    }
    g_textRevealSpeed = charactersPerSecond;
    if (g_textRevealSpeed == 0.0f)
        g_revealedCharacters = static_cast<float>(g_dialogUnicode.getSize());
}

// Экспорт DLL: открывает и зацикливает потоковую фоновую музыку (WAV / OGG / FLAC).
EXPORT void PlayMusic(const char *trackName)
{
    if (!trackName || trackName[0] == '\0') return;

    g_isFadingOut = false;
    try {
        if (!g_music)
            g_music = std::make_unique<sf::Music>();
        g_music->stop();

        if (g_music->openFromFile(PathFromUtf8(trackName))) {
            g_music->setLooping(true);
            g_music->setVolume(g_musicVolume);
            g_music->play();
        } else {
            SetLastError(std::string("Failed to load background music: ") + trackName);
        }
    } catch (const std::exception &exception) {
        SetLastError(std::string("Failed to play background music: ") + exception.what());
    }
}

// Экспорт DLL: воспроизводит разовый SFX-эффект в пуле до 16 одновременных каналов (с кольцевой перезаписью старых).
EXPORT void PlaySound(const char *soundPath)
{
    if (!soundPath || soundPath[0] == '\0')
        return;

    try {
        std::size_t slot = g_soundInstances.size();
        for (std::size_t index = 0; index < g_soundInstances.size(); ++index) {
            if (g_soundInstances[index]->sound.getStatus() == sf::SoundSource::Status::Stopped) {
                slot = index;
                break;
            }
        }

        if (slot == g_soundInstances.size() && g_soundInstances.size() < MAX_SOUND_INSTANCES) {
            g_soundInstances.push_back(std::make_unique<SoundInstance>(soundPath));
        } else {
            if (slot == g_soundInstances.size()) {
                slot = g_nextSoundInstance % g_soundInstances.size();
                ++g_nextSoundInstance;
            }
            auto replacement = std::make_unique<SoundInstance>(soundPath);
            g_soundInstances[slot]->sound.stop();
            g_soundInstances[slot] = std::move(replacement);
        }

        g_soundInstances[slot]->sound.setVolume(g_sfxVolume);
        g_soundInstances[slot]->sound.play();
    } catch (const std::exception &exception) {
        SetLastError(exception.what());
    }
}

// Экспорт DLL: мгновенно останавливает все активные звуковые эффекты.
EXPORT void StopSounds()
{
    for (const auto &instance : g_soundInstances)
        instance->sound.stop();
}

// Экспорт DLL: копирует накопленные ошибки ресурсов в UTF-8 буфер вызывающей стороны и очищает буфер.
EXPORT int GetLastErrorMessage(char *buffer, int capacity)
{
    if (g_lastError.empty() || !buffer || capacity <= 0)
        return 0;

    const int messageLength = static_cast<int>(g_lastError.size());
    const int bytesToCopy = std::min(messageLength, capacity - 1);
    std::memcpy(buffer, g_lastError.data(), static_cast<std::size_t>(bytesToCopy));
    buffer[bytesToCopy] = '\0';
    g_lastError.clear();
    return messageLength;
}

// Экспорт DLL: останавливает воспроизведение фоновой музыки и отменяет активный FadeOut.
EXPORT void StopMusic()
{
    if (g_music)
        g_music->stop();
    g_isFadingOut = false;
}

// Экспорт DLL: изменяет громкость фоновой музыки (0..100%).
EXPORT void SetMusicVolume(float volume)
{
    g_musicVolume = std::clamp(volume, 0.0f, 100.0f);
    if (g_music && !g_isFadingOut)
        g_music->setVolume(g_musicVolume);
}

// Экспорт DLL: запускает плавное затухание фоновой музыки за указанное число секунд.
EXPORT void StartMusicFadeOut(float durationSeconds)
{
    if (!g_music)
        return;
    if (durationSeconds <= 0.0f) {
        StopMusic();
        return;
    }
    g_fadeDuration = durationSeconds;
    g_fadeTimer = durationSeconds;
    g_isFadingOut = true;
}

// Главная функция кадра (вызывается в цикле 60 FPS из C# потока):
// 1) обновляет печатную машинку, 2) обрабатывает клавиатуру и мышь по приоритету экранов/модалов,
// 3) тикает VFX и 2D-головоломку, 4) рисует активный режим (MainMenu / Settings / Puzzle2D / Playing) и оверлеи.
EXPORT bool TickEngine(float deltaTime)
{
    if (!g_window || !g_window->isOpen()) return false;
    const float safeDt = std::clamp(deltaTime, 0.0f, 0.05f);
    g_uiClockTime += safeDt;

    const bool playingMode = (g_screenMode == ScreenMode::Playing);
    const bool skipMode = playingMode && (g_uiState & UI_SKIP_MODE) != 0 && g_currentSceneSeen;
    const bool autoMode = playingMode && (g_uiState & UI_AUTO_MODE) != 0;
    const float revealSpeed = skipMode ? 10000.0f : g_textRevealSpeed;
    if (playingMode && revealSpeed > 0.0f && g_revealedCharacters < static_cast<float>(g_dialogUnicode.getSize()))
        g_revealedCharacters = std::min(
            static_cast<float>(g_dialogUnicode.getSize()),
            g_revealedCharacters + revealSpeed * safeDt);

    const sf::Vector2u windowSize = g_window->getSize();
    if (windowSize.x == 0 || windowSize.y == 0)
        return true;
    if (windowSize.x != g_uiViewSize.x || windowSize.y != g_uiViewSize.y) {
        UpdateLogicalViewFromWindow();
    }
    const float width = g_logicalWidth;
    const float height = LOGICAL_HEIGHT;

    const bool dialogueHidden = (g_uiState & UI_HIDE_DIALOGUE) != 0;
    const bool historyOpen = (g_uiState & UI_HISTORY_OPEN) != 0;
    const UiRect dialogueBounds = dialogueHidden
        ? UiRect{0.0f, height, width, 0.0f}
        : GetDialogueBounds(width, height);
    const std::vector<ChoiceLayout> &choiceLayouts = GetCachedChoiceLayouts(width, dialogueBounds);
    const std::vector<UiRect> toolbarButtons = GetToolbarButtons(width);

    while (const std::optional<sf::Event> event = g_window->pollEvent())
    {
        if (event->is<sf::Event::Closed>()) {
            g_window->close();
            return false;
        }

        if (const auto *keyEvent = event->getIf<sf::Event::KeyPressed>()) {
            // F11 или Alt+Enter переключают безрамочный полный экран на любом экране игры.
            if (keyEvent->code == sf::Keyboard::Key::F11 ||
                (keyEvent->code == sf::Keyboard::Key::Enter && keyEvent->alt)) {
                g_draggingSlider = -1;
                RecreateWindow(!g_isFullscreen);
                break;
            }

            if (g_screenMode == ScreenMode::Settings) {
                if (keyEvent->code == sf::Keyboard::Key::Escape) {
                    g_draggingSlider = -1;
                    g_screenMode = g_settingsReturnMode;
                }
                continue;
            }

            if (g_screenMode == ScreenMode::MainMenu) {
                if (keyEvent->code == sf::Keyboard::Key::Escape) {
                    if (g_achievementsOpen) {
                        g_achievementsOpen = false;
                    } else if (g_supportOpen) {
                        g_supportOpen = false;
                    } else if (g_saveMenuMode != 0) {
                        if (g_uiActionCallback) g_uiActionCallback(8);
                        else g_saveMenuMode = 0;
                    } else if (g_hasActiveGame) {
                        g_screenMode = g_menuReturnMode;
                        if (g_uiActionCallback) g_uiActionCallback(11);
                    }
                }
                continue;
            }

            if (keyEvent->code == sf::Keyboard::Key::N) {
                g_notebookOpen = !g_notebookOpen;
                if (g_notebookOpen) g_uiState &= ~UI_HISTORY_OPEN;
                continue;
            }
            if (keyEvent->code == sf::Keyboard::Key::Escape && g_notebookOpen) {
                g_notebookOpen = false;
                continue;
            }

            // Обработка клавиш в режиме 2D-головоломки (E / Enter / Space — осмотр, ESC — меню).
            if (g_screenMode == ScreenMode::Puzzle2D) {
                if (keyEvent->code == sf::Keyboard::Key::Escape) {
                    g_hasActiveGame = true;
                    g_menuReturnMode = ScreenMode::Puzzle2D;
                    g_screenMode = ScreenMode::MainMenu;
                    if (g_uiActionCallback) g_uiActionCallback(9);
                } else if (keyEvent->code == sf::Keyboard::Key::E ||
                           keyEvent->code == sf::Keyboard::Key::Enter ||
                           keyEvent->code == sf::Keyboard::Key::Space) {
                    if (Puzzle2D::HandleInteract(g_puzzleState)) {
                        const int optFound = g_puzzleState.optionalCollected;
                        const int mistakes = g_puzzleState.mistakes;
                        Puzzle2D::Reset(g_puzzleState);
                        g_screenMode = ScreenMode::Playing;
                        g_menuReturnMode = ScreenMode::Playing;
                        g_sceneFadeAlpha = 0.85f;
                        if (g_puzzleCompletedCallback)
                            g_puzzleCompletedCallback(optFound, mistakes);
                    }
                }
                continue;
            }

            if (keyEvent->code == sf::Keyboard::Key::F5 && g_hotkeyCallback)
                g_hotkeyCallback(100);
            else if (keyEvent->code == sf::Keyboard::Key::F9 && g_hotkeyCallback)
                g_hotkeyCallback(200);
            else if (keyEvent->code == sf::Keyboard::Key::H && g_uiActionCallback)
                g_uiActionCallback(4);
            else if (keyEvent->code == sf::Keyboard::Key::A && g_uiActionCallback)
                g_uiActionCallback(3);
            else if (keyEvent->code == sf::Keyboard::Key::T && g_uiActionCallback)
                g_uiActionCallback(5);
            else if (keyEvent->code == sf::Keyboard::Key::L && g_uiActionCallback)
                g_uiActionCallback(2);
            else if (keyEvent->code == sf::Keyboard::Key::Escape && historyOpen && g_uiActionCallback)
                g_uiActionCallback(2);
            else if (keyEvent->code == sf::Keyboard::Key::Escape &&
                     g_saveMenuMode != 0 && g_uiActionCallback)
                g_uiActionCallback(8);
            else if (keyEvent->code == sf::Keyboard::Key::Escape) {
                g_hasActiveGame = true;
                g_screenMode = ScreenMode::MainMenu;
                if (g_uiActionCallback) g_uiActionCallback(9);
            }
            else if (keyEvent->code == sf::Keyboard::Key::Space && g_uiActionCallback)
                g_uiActionCallback(6);
        } else if (const auto *keyEvent = event->getIf<sf::Event::KeyReleased>()) {
            if (g_screenMode == ScreenMode::Playing &&
                keyEvent->code == sf::Keyboard::Key::Space && g_uiActionCallback)
                g_uiActionCallback(7);
        }

        if (const auto *mouseMove = event->getIf<sf::Event::MouseMoved>()) {
            if (g_screenMode == ScreenMode::Settings && g_draggingSlider >= 0) {
                const sf::Vector2f uiPos = MapMouseToUi(mouseMove->position);
                const UiRect panel = GetSettingsPanelBounds(width, height);
                ApplySliderValue(g_draggingSlider, uiPos.x, panel);
            }
        }

        if (const auto *mouseRelease = event->getIf<sf::Event::MouseButtonReleased>()) {
            if (mouseRelease->button == sf::Mouse::Button::Left)
                g_draggingSlider = -1;
        }

        if (const auto *mouseEvent = event->getIf<sf::Event::MouseButtonPressed>()) {
            if (mouseEvent->button != sf::Mouse::Button::Left)
                continue;

            const sf::Vector2f uiClick = MapMouseToUi(mouseEvent->position);
            const float mouseX = uiClick.x;
            const float mouseY = uiClick.y;

            // Save/Load overlay works both from Playing and MainMenu
            if (g_saveMenuMode != 0) {
                const UiRect panel = GetSaveSlotPanel(width, height);
                const UiRect closeButton{panel.left + panel.width - 112.0f,
                                         panel.top + 24.0f, 84.0f, 36.0f};
                if (!panel.contains(mouseX, mouseY) || closeButton.contains(mouseX, mouseY)) {
                    if (g_uiActionCallback) g_uiActionCallback(8);
                    else g_saveMenuMode = 0;
                    continue;
                }

                for (std::size_t slot = 0; slot < g_saveSlotDescriptions.size(); ++slot) {
                    if (GetSaveSlotBounds(panel, slot).contains(mouseX, mouseY)) {
                        const int action = (g_saveMenuMode == 1 ? 100 : 200) +
                            static_cast<int>(slot);
                        if (g_uiActionCallback)
                            g_uiActionCallback(action);
                        break;
                    }
                }
                continue;
            }

            // Settings Screen input
            if (g_screenMode == ScreenMode::Settings) {
                const UiRect panel = GetSettingsPanelBounds(width, height);
                const float modeY = panel.top + 98.0f;
                const float resY = panel.top + 148.0f;
                const UiRect windowedBtn{panel.left + 260.0f, modeY, 176.0f, 38.0f};
                const UiRect fullscreenBtn{panel.left + 448.0f, modeY, 176.0f, 38.0f};
                const UiRect resPrevBtn{panel.left + 260.0f, resY, 44.0f, 38.0f};
                const UiRect resNextBtn{panel.left + 580.0f, resY, 44.0f, 38.0f};
                const UiRect resetBtn{panel.left + panel.width - 284.0f, panel.top + panel.height - 58.0f, 124.0f, 40.0f};
                const UiRect backBtn{panel.left + panel.width - 148.0f, panel.top + panel.height - 58.0f, 116.0f, 40.0f};

                if (!panel.contains(mouseX, mouseY) || backBtn.contains(mouseX, mouseY)) {
                    g_draggingSlider = -1;
                    g_screenMode = g_settingsReturnMode;
                    continue;
                }
                if (windowedBtn.contains(mouseX, mouseY)) {
                    if (g_isFullscreen) {
                        RecreateWindow(false);
                        break;
                    }
                    continue;
                }
                if (fullscreenBtn.contains(mouseX, mouseY)) {
                    if (!g_isFullscreen) {
                        RecreateWindow(true);
                        break;
                    }
                    continue;
                }
                if (resPrevBtn.contains(mouseX, mouseY) || resNextBtn.contains(mouseX, mouseY)) {
                    const auto presets = GetAvailableWindowResolutions();
                    std::size_t idx = 0;
                    for (std::size_t i = 0; i < presets.size(); ++i) {
                        if (presets[i].first == g_windowedWidth && presets[i].second == g_windowedHeight) {
                            idx = i;
                            break;
                        }
                    }
                    if (resNextBtn.contains(mouseX, mouseY))
                        idx = (idx + 1) % presets.size();
                    else
                        idx = (idx + presets.size() - 1) % presets.size();
                    g_windowedWidth = presets[idx].first;
                    g_windowedHeight = presets[idx].second;
                    RecreateWindow(false);
                    break;
                }
                if (resetBtn.contains(mouseX, mouseY)) {
                    SetMusicVolume(100.0f);
                    SetSfxVolume(100.0f);
                    g_textRevealSpeed = 42.0f;
                    g_fontSize = 19;
                    continue;
                }

                for (int i = 0; i < 4; ++i) {
                    const UiRect track = GetSettingsSliderTrack(panel, i);
                    const UiRect hitArea{track.left - 14.0f, track.top - 16.0f, track.width + 28.0f, track.height + 32.0f};
                    if (hitArea.contains(mouseX, mouseY)) {
                        g_draggingSlider = i;
                        ApplySliderValue(i, mouseX, panel);
                        break;
                    }
                }
                continue;
            }

            // Main Menu input
            if (g_screenMode == ScreenMode::MainMenu) {
                if (g_achievementsOpen || g_supportOpen) {
                    const float panelW = std::min(780.0f, width - 64.0f);
                    const float panelH = std::min(540.0f, height - 80.0f);
                    const UiRect modal{std::round((width - panelW) * 0.5f),
                                       std::round((height - panelH) * 0.5f), panelW, panelH};
                    const UiRect closeBtn{modal.left + modal.width - 116.0f, modal.top + 22.0f, 88.0f, 36.0f};
                    if (g_supportOpen) {
                        const UiRect boostyRect{modal.left + 28.0f, modal.top + 114.0f, modal.width - 56.0f, 92.0f};
                        const UiRect daRect{modal.left + 28.0f, modal.top + 224.0f, modal.width - 56.0f, 92.0f};
                        if (boostyRect.contains(mouseX, mouseY)) {
                            if (g_uiActionCallback) g_uiActionCallback(971);
                            continue;
                        }
                        if (daRect.contains(mouseX, mouseY)) {
                            if (g_uiActionCallback) g_uiActionCallback(972);
                            continue;
                        }
                    }
                    if (!modal.contains(mouseX, mouseY) || closeBtn.contains(mouseX, mouseY)) {
                        g_achievementsOpen = false;
                        g_supportOpen = false;
                    }
                    continue;
                }

                const auto items = GetMainMenuItems(width, height);
                for (const auto &item : items) {
                    if (!item.bounds.contains(mouseX, mouseY))
                        continue;

                    if (item.actionCode == 99) {
                        g_settingsReturnMode = ScreenMode::MainMenu;
                        g_screenMode = ScreenMode::Settings;
                    } else if (item.actionCode == 98) {
                        g_achievementsOpen = true;
                    } else if (item.actionCode == 97) {
                        g_supportOpen = true;
                    } else if (item.actionCode == 13) {
                        if (g_uiActionCallback) g_uiActionCallback(13);
                        g_window->close();
                        return false;
                    } else if (item.actionCode == 11) {
                        g_screenMode = g_menuReturnMode;
                        g_sceneFadeAlpha = 0.75f;
                        if (g_uiActionCallback) g_uiActionCallback(11);
                    } else if (item.actionCode == 10) {
                        g_notebookCards.clear();
                        g_notebookOpen = false;
                        g_selectedCardIndex = 0;
                        Puzzle2D::Reset(g_puzzleState);
                        g_menuReturnMode = ScreenMode::Playing;
                        g_hasActiveGame = true;
                        g_screenMode = ScreenMode::Playing;
                        g_sceneFadeAlpha = 0.9f;
                        if (g_uiActionCallback) g_uiActionCallback(10);
                    } else if (item.actionCode == 12) {
                        if (g_uiActionCallback) g_uiActionCallback(12);
                    }
                    break;
                }
                continue;
            }

            // Investigation Notebook overlay input
            if (g_notebookOpen) {
                const float panelW = std::min(880.0f, width - 64.0f);
                const float panelH = std::min(580.0f, height - 80.0f);
                const UiRect nbPanel{std::round((width - panelW) * 0.5f),
                                     std::round((height - panelH) * 0.5f), panelW, panelH};
                const UiRect closeBtn{nbPanel.left + nbPanel.width - 116.0f, nbPanel.top + 22.0f, 88.0f, 36.0f};
                if (!nbPanel.contains(mouseX, mouseY) || closeBtn.contains(mouseX, mouseY)) {
                    g_notebookOpen = false;
                    continue;
                }
                for (std::size_t idx = 0; idx < g_notebookCards.size(); ++idx) {
                    const UiRect tabRect{nbPanel.left + 26.0f, nbPanel.top + 96.0f + static_cast<float>(idx) * 52.0f, 220.0f, 44.0f};
                    if (tabRect.contains(mouseX, mouseY)) {
                        g_selectedCardIndex = idx;
                        break;
                    }
                }
                continue;
            }

            // В режиме 2D-головоломки клик мыши удобно закрывает окно осмотра или взаимодействует с объектом.
            if (g_screenMode == ScreenMode::Puzzle2D) {
                if (Puzzle2D::HandleInteract(g_puzzleState)) {
                    const int optFound = g_puzzleState.optionalCollected;
                    const int mistakes = g_puzzleState.mistakes;
                    Puzzle2D::Reset(g_puzzleState);
                    g_screenMode = ScreenMode::Playing;
                    g_menuReturnMode = ScreenMode::Playing;
                    g_sceneFadeAlpha = 0.85f;
                    if (g_puzzleCompletedCallback)
                        g_puzzleCompletedCallback(optFound, mistakes);
                }
                continue;
            }

            // Playing mode toolbar
            bool clickedToolbar = false;
            for (std::size_t index = 0; index < toolbarButtons.size(); ++index) {
                if (!toolbarButtons[index].contains(mouseX, mouseY))
                    continue;
                if (index == 6) {
                    g_notebookOpen = !g_notebookOpen;
                    if (g_notebookOpen) g_uiState &= ~UI_HISTORY_OPEN;
                } else if (index == 7) {
                    g_notebookOpen = false;
                    g_hasActiveGame = true;
                    g_screenMode = ScreenMode::MainMenu;
                    if (g_uiActionCallback) g_uiActionCallback(9);
                } else if (g_uiActionCallback) {
                    g_uiActionCallback(static_cast<int>(index));
                }
                clickedToolbar = true;
                break;
            }
            if (clickedToolbar)
                continue;

            if (historyOpen) {
                if (g_uiActionCallback)
                    g_uiActionCallback(2);
                continue;
            }

            if (dialogueHidden)
                continue;

            bool clickedChoice = false;
            for (std::size_t i = 0; i < choiceLayouts.size(); ++i) {
                if (choiceLayouts[i].bounds.contains(mouseX, mouseY)) {
                    if (g_choiceCallback)
                        g_choiceCallback(static_cast<int>(i));
                    clickedChoice = true;
                    break;
                }
            }

            if (!clickedChoice) {
                if (g_revealedCharacters < static_cast<float>(g_dialogUnicode.getSize())) {
                    g_revealedCharacters = static_cast<float>(g_dialogUnicode.getSize());
                } else if (g_clickCallback) {
                    g_clickCallback();
                    g_skipAdvanceRequested = false;
                    g_skipAdvanceTimer = 0.0f;
                }
            }
        }
    }

    UpdateVFX(deltaTime);
    if (g_screenMode == ScreenMode::Puzzle2D) {
        Puzzle2D::Update(g_puzzleState, safeDt, g_window->hasFocus() && !g_notebookOpen);
    }

    if (playingMode && ((skipMode && !g_currentSceneIsChoice) || autoMode) &&
        g_revealedCharacters >= static_cast<float>(g_dialogUnicode.getSize()) &&
        !g_skipAdvanceRequested && g_clickCallback) {
        g_skipAdvanceTimer += std::max(0.0f, deltaTime);
        if (g_skipAdvanceTimer >= (autoMode ? 1.1f : 0.22f)) {
            g_skipAdvanceRequested = true;
            g_clickCallback();
        }
    } else if (!skipMode && !autoMode) {
        g_skipAdvanceTimer = 0.0f;
    }

    const sf::Vector2f mouseUi = MapMouseToUi(sf::Mouse::getPosition(*g_window));
    const float mouseX = mouseUi.x;
    const float mouseY = mouseUi.y;

    const sf::Color themeWindowBase = g_customWindowBgColor.value_or(sf::Color(20, 22, 27, 238));
    const sf::Color themeAccent = g_customWindowAccentColor.value_or(sf::Color(204, 42, 62, 245));
    const std::uint8_t windowAlpha = g_customWindowBgColor.has_value()
        ? (themeWindowBase.a == 255 ? 238 : themeWindowBase.a)
        : 238;
    const sf::Color windowFill(themeWindowBase.r, themeWindowBase.g, themeWindowBase.b, windowAlpha);
    const sf::Color windowOutline(themeAccent.r, themeAccent.g, themeAccent.b, 240);

    g_window->setView(g_uiView);
    g_window->clear(sf::Color(14, 15, 20));

    if (g_screenMode == ScreenMode::MainMenu) {
        RenderMainMenu(*g_window, width, height, mouseX, mouseY, themeAccent);
    } else if (g_screenMode == ScreenMode::Settings) {
        RenderSettingsScreen(*g_window, width, height, mouseX, mouseY, g_menuAccentColor.value_or(themeAccent));
    } else if (g_screenMode == ScreenMode::Puzzle2D) {
        // Отрисовка 2D пиксельной комнаты в физических пикселях окна для идеального целочисленного масштаба.
        const sf::Vector2u curSz = g_window->getSize();
        const float physW = static_cast<float>(curSz.x);
        const float physH = static_cast<float>(curSz.y);
        g_window->setView(sf::View(sf::FloatRect({0.0f, 0.0f}, {physW, physH})));
        Puzzle2D::Render(*g_window, g_font ? &(*g_font) : nullptr, g_puzzleState, physW, physH);
        g_window->setView(g_uiView);
    } else {
        // Playing scene with shake view
        sf::View activeView = g_uiView;
        if (g_shakeTimer > 0.0f && g_shakeDuration > 0.0f) {
            thread_local std::mt19937 rng{std::random_device{}()};
            std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
            const float factor = g_shakeTimer / g_shakeDuration;
            activeView.move({dist(rng) * g_shakeIntensity * factor,
                             dist(rng) * g_shakeIntensity * factor});
        }
        g_window->setView(activeView);

        DrawBackgroundCover(*g_window, width, height);
        RenderCharacter(*g_window, g_targetCharX, g_targetCharY, width);
        RenderWeather(*g_window, width, height);

        // Keep interface geometry stable while scene shakes
        g_window->setView(g_uiView);

        // Subtle cinematic vignette at bottom for depth under dialogue box
        if (!dialogueHidden) {
            DrawVerticalGradient(*g_window, {0.0f, height * 0.56f, width, height * 0.44f},
                                 sf::Color(8, 9, 13, 0),
                                 sf::Color(8, 9, 13, 155));
        }

        const std::array<std::string, 8> buttonLabels = {
            "SAVE", "LOAD", "HISTORY", "AUTO", "HIDE UI", "SKIP", "NOTES", "MENU"
        };
        for (std::size_t index = 0; index < toolbarButtons.size(); ++index) {
            const bool hovered = toolbarButtons[index].contains(mouseX, mouseY);
            const bool active = (index == 3 && autoMode) ||
                                (index == 4 && dialogueHidden) ||
                                (index == 5 && (g_uiState & UI_SKIP_MODE) != 0) ||
                                (index == 6 && g_notebookOpen);
            DrawButton(*g_window, toolbarButtons[index], buttonLabels[index], hovered, active, themeAccent, 12);
        }

        if (!dialogueHidden) {
            DrawStyledPanel(*g_window, dialogueBounds, 15.0f,
                            windowFill,
                            windowOutline,
                            2.2f, 7.0f);

            // Inner metallic accent border
            DrawStyledPanel(*g_window,
                            {dialogueBounds.left + 5.0f, dialogueBounds.top + 5.0f,
                             dialogueBounds.width - 10.0f, dialogueBounds.height - 10.0f},
                            11.0f,
                            sf::Color(255, 255, 255, 0),
                            sf::Color(255, 255, 255, 34),
                            1.0f, 0.0f);

            if (g_font) {
                const unsigned int dialogueSize = static_cast<unsigned int>(std::clamp(g_fontSize, 13, 28));
                const unsigned int nameSize = static_cast<unsigned int>(std::clamp(g_fontSize + 3, 16, 30));
                const float contentLeft = dialogueBounds.left + 32.0f;
                const float contentWidth = dialogueBounds.width - 64.0f;

                if (!g_characterName.empty()) {
                    const sf::String name = sf::String::fromUtf8(g_characterName.begin(), g_characterName.end());
                    const float nameTextWidth = MeasureText(*g_font, name, nameSize);
                    const float nameBoxWidth = std::round(std::clamp(nameTextWidth + 48.0f, 150.0f, dialogueBounds.width * 0.65f));
                    const float nameBoxHeight = std::round(static_cast<float>(nameSize) + 20.0f);
                    const UiRect nameBox{
                        std::round(dialogueBounds.left + 26.0f),
                        std::round(dialogueBounds.top - nameBoxHeight + 8.0f),
                        nameBoxWidth,
                        nameBoxHeight
                    };

                    DrawStyledPanel(*g_window, nameBox, 11.0f,
                                    sf::Color(themeAccent.r, themeAccent.g, themeAccent.b, 246),
                                    sf::Color(238, 240, 246, 215),
                                    2.0f, 4.0f);

                    DrawShadowedLabel(*g_window, g_characterName,
                                      nameBox.left + 24.0f, nameBox.top + 8.0f,
                                      nameSize, sf::Color::White, sf::Color(16, 8, 12, 195), 1.5f, true);
                }

                const float textTop = dialogueBounds.top + 28.0f;
                const std::size_t visibleCharacters = std::min(
                    g_dialogUnicode.getSize(),
                    static_cast<std::size_t>(std::max(0.0f, g_revealedCharacters)));
                const float lineHeight = std::max(20.0f, static_cast<float>(dialogueSize) * 1.44f);
                const std::size_t maxDialogueLines = static_cast<std::size_t>(
                    std::max(1.0f, std::floor((dialogueBounds.top + dialogueBounds.height -
                                              textTop - 30.0f) / lineHeight)));
                if (g_dialogueWrapDirty ||
                    g_cachedDialogueFontSize != dialogueSize ||
                    std::abs(g_cachedDialogueWidth - contentWidth) > 0.5f ||
                    g_cachedDialogueMaxLines != maxDialogueLines)
                {
                    g_cachedDialogueLines = WrapText(g_dialogUnicode, *g_font, dialogueSize,
                                                     contentWidth, maxDialogueLines);
                    g_cachedDialogueFontSize = dialogueSize;
                    g_cachedDialogueWidth = contentWidth;
                    g_cachedDialogueMaxLines = maxDialogueLines;
                    g_dialogueWrapDirty = false;
                }

                std::size_t remaining = visibleCharacters;
                const bool showAll = (visibleCharacters >= g_dialogUnicode.getSize());
                for (std::size_t i = 0; i < g_cachedDialogueLines.size(); ++i) {
                    if (!showAll && remaining == 0)
                        break;
                    const std::size_t lineLen = g_cachedDialogueLines[i].getSize();
                    const sf::String visibleLine = (showAll || remaining >= lineLen)
                        ? g_cachedDialogueLines[i]
                        : g_cachedDialogueLines[i].substring(0, remaining);
                    if (!showAll)
                        remaining = (remaining > lineLen) ? (remaining - lineLen - 1) : 0;

                    const float lineY = std::round(textTop + static_cast<float>(i) * lineHeight);
                    sf::Text lineShadow = MakeCrispText(*g_font, visibleLine, dialogueSize, false);
                    lineShadow.setPosition({std::round(contentLeft + 1.0f), lineY + 1.0f});
                    lineShadow.setFillColor(sf::Color(0, 0, 0, 175));
                    g_window->draw(lineShadow);

                    sf::Text line = MakeCrispText(*g_font, visibleLine, dialogueSize, false);
                    line.setPosition({std::round(contentLeft), lineY});
                    line.setFillColor(sf::Color(238, 240, 246));
                    g_window->draw(line);
                }

                const float progress = g_dialogUnicode.getSize() == 0 ? 1.0f :
                    std::clamp(g_revealedCharacters / static_cast<float>(g_dialogUnicode.getSize()), 0.0f, 1.0f);
                const float trackLeft = std::round(dialogueBounds.left + 18.0f);
                const float trackWidth = std::max(0.0f, dialogueBounds.width - 36.0f);
                const float trackY = std::round(dialogueBounds.top + dialogueBounds.height - 11.0f);
                sf::ConvexShape progressTrack = MakeRoundedRect({trackLeft, trackY, trackWidth, 3.0f}, 1.5f, 6);
                progressTrack.setFillColor(sf::Color(58, 62, 74, 190));
                g_window->draw(progressTrack);
                if (progress > 0.01f) {
                    sf::ConvexShape progressFill = MakeRoundedRect({trackLeft, trackY, std::max(3.0f, trackWidth * progress), 3.0f}, 1.5f, 6);
                    progressFill.setFillColor(sf::Color(themeAccent.r, themeAccent.g, themeAccent.b, 240));
                    g_window->draw(progressFill);
                }

                if (progress >= 1.0f && !g_currentSceneIsChoice) {
                    const float bounce = std::sin(g_uiClockTime * 6.0f) * 3.0f;
                    const float triX = std::round(dialogueBounds.left + dialogueBounds.width - 32.0f);
                    const float triY = std::round(dialogueBounds.top + dialogueBounds.height - 28.0f + bounce);
                    sf::ConvexShape indicator(3);
                    indicator.setPoint(0, {triX - 7.0f, triY - 5.0f});
                    indicator.setPoint(1, {triX + 7.0f, triY - 5.0f});
                    indicator.setPoint(2, {triX, triY + 5.0f});
                    indicator.setFillColor(sf::Color(themeAccent.r, themeAccent.g, themeAccent.b, 245));
                    indicator.setOutlineColor(sf::Color(246, 246, 250, 210));
                    indicator.setOutlineThickness(1.2f);
                    g_window->draw(indicator);
                }
            }
        }

        for (const auto &layout : choiceLayouts) {
            if (dialogueHidden || historyOpen)
                break;
            const bool hovered = layout.bounds.contains(mouseX, mouseY);
            const sf::Color fill = hovered
                ? sf::Color(
                    static_cast<std::uint8_t>(std::min(255, (static_cast<int>(windowFill.r) * 2 + static_cast<int>(themeAccent.r)) / 3)),
                    static_cast<std::uint8_t>(std::min(255, (static_cast<int>(windowFill.g) * 2 + static_cast<int>(themeAccent.g)) / 3)),
                    static_cast<std::uint8_t>(std::min(255, (static_cast<int>(windowFill.b) * 2 + static_cast<int>(themeAccent.b)) / 3)),
                    246)
                : sf::Color(windowFill.r, windowFill.g, windowFill.b, 238);
            const sf::Color outline = hovered
                ? sf::Color(themeAccent.r, themeAccent.g, themeAccent.b, 252)
                : sf::Color(102, 108, 122, 210);
            DrawStyledPanel(*g_window, layout.bounds, 12.0f, fill, outline, hovered ? 2.4f : 1.8f, 4.5f);

            if (hovered) {
                sf::ConvexShape arrow(3);
                const float arrowY = layout.bounds.top + layout.bounds.height * 0.5f;
                const float arrowX = layout.bounds.left + 16.0f;
                arrow.setPoint(0, {arrowX - 4.0f, arrowY - 5.5f});
                arrow.setPoint(1, {arrowX - 4.0f, arrowY + 5.5f});
                arrow.setPoint(2, {arrowX + 4.5f, arrowY});
                arrow.setFillColor(sf::Color(themeAccent.r, themeAccent.g, themeAccent.b, 252));
                g_window->draw(arrow);
            }

            if (g_font) {
                const unsigned int choiceSize = static_cast<unsigned int>(
                    std::clamp(g_fontSize - 1, 13, 22));
                const float lineHeight = std::max(18.0f, static_cast<float>(choiceSize) * 1.35f);
                const float textHeight = static_cast<float>(layout.lines.size()) * lineHeight;
                float lineY = layout.bounds.top + (layout.bounds.height - textHeight) * 0.5f - 2.0f;
                for (const auto &wrappedLine : layout.lines) {
                    sf::Text choiceText = MakeCrispText(*g_font, wrappedLine, choiceSize, hovered);
                    choiceText.setPosition({std::round(layout.bounds.left + 30.0f), std::round(lineY)});
                    choiceText.setFillColor(hovered ? sf::Color::White : sf::Color(228, 232, 240));
                    g_window->draw(choiceText);
                    lineY += lineHeight;
                }
            }
        }

        if (historyOpen) {
            sf::RectangleShape backdrop({width, height});
            backdrop.setFillColor(sf::Color(8, 9, 13, 204));
            g_window->draw(backdrop);

            const float panelWidth = std::min(820.0f, width - 64.0f);
            const float panelHeight = std::min(height - 96.0f, 620.0f);
            const UiRect historyPanel{std::round((width - panelWidth) * 0.5f),
                                      std::round((height - panelHeight) * 0.5f),
                                      panelWidth, panelHeight};
            DrawStyledPanel(*g_window, historyPanel, 16.0f,
                            sf::Color(20, 22, 28, 248),
                            windowOutline,
                            2.2f, 8.0f);
            DrawShadowedLabel(*g_window, "ИСТОРИЯ ДИАЛОГОВ", historyPanel.left + 28.0f,
                              historyPanel.top + 22.0f, 24, sf::Color(238, 86, 104),
                              sf::Color(0, 0, 0, 175), 1.5f, true);
            DrawLabel(*g_window, "ESC  /  клик вне окна чтобы закрыть",
                      historyPanel.left + 28.0f, historyPanel.top + 56.0f, 13,
                      sf::Color(152, 158, 172));

            if (g_font && panelHeight > 130.0f) {
                float y = historyPanel.top + 96.0f;
                const float maxY = historyPanel.top + historyPanel.height - 24.0f;
                std::size_t shown = 0;
                for (auto iterator = g_dialogueHistory.rbegin();
                     iterator != g_dialogueHistory.rend() && y + 40.0f < maxY &&
                     shown < 12; ++iterator, ++shown) {
                    const std::size_t separator = iterator->find('\n');
                    const std::string speaker = iterator->substr(0, separator);
                    const std::string line = separator == std::string::npos
                        ? std::string{} : iterator->substr(separator + 1);
                    DrawLabel(*g_window, speaker.empty() ? "ПОВЕСТВОВАНИЕ" : speaker,
                              historyPanel.left + 28.0f, y, 14,
                              sf::Color(235, 86, 104), true);
                    y += 22.0f;
                    const sf::String historyText = sf::String::fromUtf8(line.begin(), line.end());
                    const auto lines = WrapText(historyText, *g_font, 15,
                                                historyPanel.width - 56.0f, 2);
                    for (const auto &wrappedLine : lines) {
                        sf::Text entry = MakeCrispText(*g_font, wrappedLine, 15, false);
                        entry.setPosition({std::round(historyPanel.left + 28.0f), std::round(y)});
                        entry.setFillColor(sf::Color(226, 230, 238));
                        g_window->draw(entry);
                        y += 21.0f;
                    }
                    y += 12.0f;
                }
            }
        }
    }

    // Блокнот расследования работает поверх обоих игровых режимов (Playing и Puzzle2D).
    if ((g_screenMode == ScreenMode::Playing || g_screenMode == ScreenMode::Puzzle2D) && g_notebookOpen) {
            sf::RectangleShape backdrop({width, height});
            backdrop.setFillColor(sf::Color(8, 9, 13, 212));
            g_window->draw(backdrop);

            const float panelW = std::min(880.0f, width - 64.0f);
            const float panelH = std::min(580.0f, height - 80.0f);
            const UiRect nbPanel{std::round((width - panelW) * 0.5f),
                                 std::round((height - panelH) * 0.5f), panelW, panelH};
            DrawStyledPanel(*g_window, nbPanel, 16.0f,
                            sf::Color(19, 21, 28, 250), windowOutline, 2.2f, 8.0f);
            DrawShadowedLabel(*g_window, "БЛОКНОТ РАССЛЕДОВАНИЯ", nbPanel.left + 28.0f,
                              nbPanel.top + 22.0f, 24, sf::Color(246, 247, 250),
                              sf::Color(0, 0, 0, 175), 1.5f, true);
            DrawLabel(*g_window, "Карточки персонажей  |  N или ESC — закрыть",
                      nbPanel.left + 28.0f, nbPanel.top + 56.0f, 13, sf::Color(152, 158, 172));
            const UiRect closeBtn{nbPanel.left + nbPanel.width - 116.0f, nbPanel.top + 22.0f, 88.0f, 36.0f};
            DrawButton(*g_window, closeBtn, "ЗАКРЫТЬ", closeBtn.contains(mouseX, mouseY), false, themeAccent, 12);

            if (g_notebookCards.empty()) {
                DrawLabel(*g_window, "Пока нет записей. По мере прохождения здесь появятся карточки персонажей и улики.",
                          nbPanel.left + 28.0f, nbPanel.top + 120.0f, 16, sf::Color(186, 192, 206));
            } else {
                if (g_selectedCardIndex >= g_notebookCards.size())
                    g_selectedCardIndex = 0;

                // Left column: Character tabs
                for (std::size_t idx = 0; idx < g_notebookCards.size(); ++idx) {
                    const UiRect tabRect{nbPanel.left + 26.0f, nbPanel.top + 96.0f + static_cast<float>(idx) * 52.0f, 220.0f, 44.0f};
                    DrawButton(*g_window, tabRect, g_notebookCards[idx].name,
                               tabRect.contains(mouseX, mouseY), idx == g_selectedCardIndex, themeAccent, 14);
                }

                // Right panel: Facts for selected character
                const UiRect rightArea{nbPanel.left + 264.0f, nbPanel.top + 96.0f, nbPanel.width - 292.0f, nbPanel.height - 122.0f};
                DrawStyledPanel(*g_window, rightArea, 12.0f, sf::Color(14, 16, 22, 235), sf::Color(70, 76, 92, 160), 1.2f, 0.0f);

                const auto &card = g_notebookCards[g_selectedCardIndex];
                DrawShadowedLabel(*g_window, card.name, rightArea.left + 22.0f, rightArea.top + 18.0f,
                                  22, sf::Color(themeAccent.r, themeAccent.g, themeAccent.b),
                                  sf::Color(0, 0, 0, 170), 1.2f, true);

                float fy = rightArea.top + 60.0f;
                const float maxFy = rightArea.top + rightArea.height - 20.0f;
                if (g_font) {
                    for (const auto &fact : card.facts) {
                        if (fy + 24.0f > maxFy) break;
                        const sf::String bullet = sf::String::fromUtf8(fact.text.begin(), fact.text.end());
                        const auto lines = WrapText(bullet, *g_font, 15, rightArea.width - 52.0f, 3);
                        for (std::size_t li = 0; li < lines.size(); ++li) {
                            sf::Text lineText = MakeCrispText(*g_font, (li == 0 ? sf::String(U"• ") : sf::String(U"  ")) + lines[li], 15, false);
                            lineText.setPosition({std::round(rightArea.left + 22.0f), std::round(fy)});
                            lineText.setFillColor(fact.crossed ? sf::Color(126, 130, 142) : sf::Color(232, 236, 244));
                            g_window->draw(lineText);

                            if (fact.crossed) {
                                const float textLogicalW = lineText.getLocalBounds().size.x / std::clamp(g_fbScale, 0.5f, 4.0f);
                                const float strikeW = std::max(40.0f, textLogicalW + 8.0f);
                                sf::RectangleShape strike({strikeW, 2.0f});
                                strike.setPosition({std::round(rightArea.left + 20.0f), std::round(fy + 10.0f)});
                                strike.setFillColor(sf::Color(224, 58, 76, 235));
                                g_window->draw(strike);
                            }
                            fy += 22.0f;
                        }
                        fy += 10.0f;
                    }
                }
            }
    }

    // Main Menu modals: Achievements & Support Authors
    if (g_screenMode == ScreenMode::MainMenu && (g_achievementsOpen || g_supportOpen)) {
        sf::RectangleShape backdrop({width, height});
        backdrop.setFillColor(sf::Color(8, 9, 13, 212));
        g_window->draw(backdrop);

        const float panelW = std::min(780.0f, width - 64.0f);
        const float panelH = std::min(540.0f, height - 80.0f);
        const UiRect modal{std::round((width - panelW) * 0.5f),
                           std::round((height - panelH) * 0.5f), panelW, panelH};
        const sf::Color menuAccent = g_menuAccentColor.value_or(themeAccent);
        DrawStyledPanel(*g_window, modal, 16.0f, sf::Color(19, 21, 28, 250),
                        sf::Color(menuAccent.r, menuAccent.g, menuAccent.b, 235), 2.2f, 8.0f);
        const UiRect closeBtn{modal.left + modal.width - 116.0f, modal.top + 22.0f, 88.0f, 36.0f};
        DrawButton(*g_window, closeBtn, "ЗАКРЫТЬ", closeBtn.contains(mouseX, mouseY), false, menuAccent, 12);

        if (g_achievementsOpen) {
            DrawShadowedLabel(*g_window, "ДОСТИЖЕНИЯ (" + std::to_string(g_achievements.size()) + ")",
                              modal.left + 28.0f, modal.top + 22.0f, 24, sf::Color(246, 247, 250),
                              sf::Color(0, 0, 0, 175), 1.5f, true);
            DrawLabel(*g_window, "Внутриигровые достижения за прохождение и секретные ветки  |  ESC — закрыть",
                      modal.left + 28.0f, modal.top + 56.0f, 13, sf::Color(152, 158, 172));
            if (g_achievements.empty()) {
                DrawLabel(*g_window, "Достижений пока нет. Начните игру, собирайте Осколки и открывайте концовки!",
                          modal.left + 28.0f, modal.top + 120.0f, 16, sf::Color(190, 196, 210));
            } else {
                float ay = modal.top + 96.0f;
                for (const auto &ach : g_achievements) {
                    if (ay + 68.0f > modal.top + modal.height - 20.0f) break;
                    DrawStyledPanel(*g_window, {modal.left + 28.0f, ay, modal.width - 56.0f, 64.0f}, 10.0f,
                                    sf::Color(26, 28, 38, 238), sf::Color(232, 176, 88, 190), 1.5f, 2.0f);
                    DrawLabel(*g_window, ach.title, modal.left + 46.0f, ay + 10.0f, 16, sf::Color(242, 194, 102), true);
                    DrawLabel(*g_window, ach.description, modal.left + 46.0f, ay + 34.0f, 13, sf::Color(210, 216, 228));
                    ay += 74.0f;
                }
            }
        } else if (g_supportOpen) {
            DrawShadowedLabel(*g_window, "ПОДДЕРЖАТЬ АВТОРОВ",
                              modal.left + 28.0f, modal.top + 22.0f, 24, sf::Color(246, 247, 250),
                              sf::Color(0, 0, 0, 175), 1.5f, true);
            DrawLabel(*g_window, "Нажмите на карточку, чтобы открыть страницу поддержки в браузере",
                      modal.left + 28.0f, modal.top + 62.0f, 14, sf::Color(186, 192, 206));

            const UiRect boostyRect{modal.left + 28.0f, modal.top + 114.0f, modal.width - 56.0f, 92.0f};
            const bool boostyHov = boostyRect.contains(mouseX, mouseY);
            DrawStyledPanel(*g_window, boostyRect, 12.0f,
                            boostyHov ? sf::Color(44, 28, 38, 246) : sf::Color(26, 28, 38, 238),
                            sf::Color(menuAccent.r, menuAccent.g, menuAccent.b, boostyHov ? 255 : 190), boostyHov ? 2.2f : 1.5f, 3.0f);
            DrawLabel(*g_window, "Boosty (эксклюзивные постеры, ранние главы и саундтрек)", modal.left + 48.0f, modal.top + 130.0f, 16, sf::Color::White, true);
            DrawLabel(*g_window, "boosty.to/mygamenovella  —  нажмите, чтобы открыть", modal.left + 48.0f, modal.top + 162.0f, 14, sf::Color(235, 110, 128));

            const UiRect daRect{modal.left + 28.0f, modal.top + 224.0f, modal.width - 56.0f, 92.0f};
            const bool daHov = daRect.contains(mouseX, mouseY);
            DrawStyledPanel(*g_window, daRect, 12.0f,
                            daHov ? sf::Color(42, 34, 24, 246) : sf::Color(26, 28, 38, 238),
                            sf::Color(232, 176, 88, daHov ? 255 : 190), daHov ? 2.2f : 1.5f, 3.0f);
            DrawLabel(*g_window, "DonationAlerts (разовая поддержка команды)", modal.left + 48.0f, modal.top + 240.0f, 16, sf::Color::White, true);
            DrawLabel(*g_window, "donationalerts.com/r/mygamenovella  —  нажмите, чтобы открыть", modal.left + 48.0f, modal.top + 272.0f, 14, sf::Color(242, 194, 102));
        }
    }

    // Save / Load modal overlay (works over both Playing and MainMenu)
    if (g_saveMenuMode != 0) {
        sf::RectangleShape backdrop({width, height});
        backdrop.setFillColor(sf::Color(8, 9, 13, 210));
        g_window->draw(backdrop);

        const UiRect panelBounds = GetSaveSlotPanel(width, height);
        DrawStyledPanel(*g_window, panelBounds, 16.0f,
                        sf::Color(20, 22, 28, 250),
                        windowOutline,
                        2.2f, 8.0f);
        DrawShadowedLabel(*g_window, g_saveMenuMode == 1 ? "СОХРАНИТЬ ИГРУ" : "ЗАГРУЗИТЬ ИГРУ",
                          panelBounds.left + 28.0f, panelBounds.top + 24.0f,
                          24, sf::Color(238, 86, 104), sf::Color(0, 0, 0, 175), 1.5f, true);
        DrawLabel(*g_window, "Выберите слот  |  F5 — быстрое сохранение  |  F9 — загрузка  |  ESC — закрыть",
                  panelBounds.left + 28.0f, panelBounds.top + 60.0f,
                  13, sf::Color(152, 158, 172));
        DrawButton(*g_window,
                   {panelBounds.left + panelBounds.width - 112.0f,
                    panelBounds.top + 24.0f, 84.0f, 36.0f},
                   "ЗАКРЫТЬ", false, false, themeAccent, 12);

        for (std::size_t slot = 0; slot < g_saveSlotDescriptions.size(); ++slot) {
            const UiRect bounds = GetSaveSlotBounds(panelBounds, slot);
            const bool hovered = bounds.contains(mouseX, mouseY);
            DrawButton(*g_window, bounds, "", hovered, false, themeAccent, 13);
            DrawLabel(*g_window, "СЛОТ " + std::to_string(slot + 1),
                      bounds.left + 16.0f, bounds.top + 12.0f,
                      14, sf::Color(235, 86, 104), true);
            const std::string fallback = g_saveMenuMode == 1
                ? "Пустой слот — нажмите для сохранения"
                : "Пустой слот";
            const std::string &slotDescription = g_saveSlotExists[slot]
                ? g_saveSlotDescriptions[slot] : fallback;
            const sf::String description = sf::String::fromUtf8(
                slotDescription.begin(), slotDescription.end());
            if (g_font) {
                const auto lines = WrapText(description, *g_font, 13,
                                            bounds.width - 32.0f, 2);
                for (std::size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
                    sf::Text line = MakeCrispText(*g_font, lines[lineIndex], 13, false);
                    line.setPosition({std::round(bounds.left + 16.0f),
                                      std::round(bounds.top + 38.0f + lineIndex * 18.0f)});
                    line.setFillColor(sf::Color(214, 218, 228));
                    g_window->draw(line);
                }
            }
        }
    }

    // Smooth scene fade-in overlay
    if (g_sceneFadeAlpha > 0.0f) {
        sf::RectangleShape fade({width, height});
        fade.setFillColor(sf::Color(8, 9, 13, static_cast<std::uint8_t>(255.0f * std::clamp(g_sceneFadeAlpha, 0.0f, 1.0f))));
        g_window->draw(fade);
    }

    if (g_flashTimer > 0.0f && g_flashDuration > 0.0f) {
        sf::RectangleShape flashOverlay({width, height});
        const float alphaFactor = std::clamp(g_flashTimer / g_flashDuration, 0.0f, 1.0f);
        sf::Color currentColor = g_flashColor;
        currentColor.a = static_cast<std::uint8_t>(255.0f * alphaFactor);
        flashOverlay.setFillColor(currentColor);
        g_window->draw(flashOverlay);
    }

    // Toast notification for Notebook updates & Achievements
    if (g_toastTimer > 0.0f && !g_toastTitle.empty()) {
        const float fadeAlpha = std::clamp(g_toastTimer < 0.5f ? (g_toastTimer / 0.5f) : 1.0f, 0.0f, 1.0f);
        const float toastW = std::min(440.0f, width - 48.0f);
        const float toastH = 68.0f;
        const UiRect toastRect{std::round(width - toastW - 24.0f), 68.0f, toastW, toastH};
        const sf::Color border = g_toastIsAchievement
            ? sf::Color(238, 186, 90, static_cast<std::uint8_t>(245 * fadeAlpha))
            : sf::Color(themeAccent.r, themeAccent.g, themeAccent.b, static_cast<std::uint8_t>(240 * fadeAlpha));
        DrawStyledPanel(*g_window, toastRect, 12.0f,
                        sf::Color(18, 20, 28, static_cast<std::uint8_t>(242 * fadeAlpha)),
                        border, 2.0f, 4.0f);
        DrawLabel(*g_window, g_toastTitle, toastRect.left + 16.0f, toastRect.top + 10.0f, 13,
                  g_toastIsAchievement
                      ? sf::Color(246, 204, 112, static_cast<std::uint8_t>(255 * fadeAlpha))
                      : sf::Color(242, 112, 132, static_cast<std::uint8_t>(255 * fadeAlpha)),
                  true);
        if (!g_toastSubtitle.empty() && g_font) {
            const sf::String sub = sf::String::fromUtf8(g_toastSubtitle.begin(), g_toastSubtitle.end());
            const auto subLines = WrapText(sub, *g_font, 13, toastRect.width - 32.0f, 1);
            if (!subLines.empty()) {
                sf::Text subText = MakeCrispText(*g_font, subLines[0], 13, false);
                subText.setPosition({std::round(toastRect.left + 16.0f), std::round(toastRect.top + 34.0f)});
                subText.setFillColor(sf::Color(226, 230, 238, static_cast<std::uint8_t>(255 * fadeAlpha)));
                g_window->draw(subText);
            }
        }
    }

    if (!g_pendingScreenshotPath.empty()) {
        sf::Texture screenshot;
        if (screenshot.resize(g_window->getSize())) {
            screenshot.update(*g_window);
            if (!screenshot.copyToImage().saveToFile(PathFromUtf8(g_pendingScreenshotPath)))
                SetLastError("Failed to save screenshot: " + g_pendingScreenshotPath);
        }
        g_pendingScreenshotPath.clear();
    }

    g_window->display();
    return true;
}
