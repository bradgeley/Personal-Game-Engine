// Bradley Christensen - 2022-2026
#include "PerformanceDebugWindow.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Camera.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Time/Time.h"
#include "Engine/Window/Window.h"
#include "Engine/Window/WindowUtils.h"
#include <cfloat>



//----------------------------------------------------------------------------------------------------------------------
constexpr int WINDOW_RESOLUTION_X = 750;
constexpr int WINDOW_RESOLUTION_Y = 750;
constexpr float GRAPH_EDGE_PAD = 25.f;
constexpr float GRAPH_OUTLINE_THICKNESS = 1.f;
constexpr float GRAPH_SECTION_OUTLINE_THICKNESS = 1.f;
constexpr float GRAPH_ROW_OUTLINE_THICKNESS = 0.25f;
constexpr float TITLE_FONT_SIZE = 37.5f;
constexpr float HEADER_FOOTER_FONT_SIZE = 28.f;                                         // Frame stats and x-axis labels
constexpr float HEADER_LINE_GAP = 4.f;

constexpr int   FRAME_HISTORY_SIZE = 300;                                               // Frames
constexpr float FRAME_HISTORY_HEIGHT = 110.f;
constexpr float FRAME_HISTORY_BOTTOM_PAD = 12.f;
constexpr float FRAME_HISTORY_FONT_SIZE = 18.f;
constexpr float FRAME_HISTORY_LINE_THICKNESS = 1.f;
constexpr float FRAME_HISTORY_GPU_LINE_THICKNESS = 2.f;
constexpr double FRAME_SECONDS_60_FPS = 1.0 / 60.0;
constexpr double FRAME_SECONDS_30_FPS = 1.0 / 30.0;

constexpr float GRAPH_TOP_PAD = TITLE_FONT_SIZE + HEADER_FOOTER_FONT_SIZE + 2.f * HEADER_LINE_GAP;   // Title, then frame stats
constexpr float GRAPH_BOTTOM_PAD = FRAME_HISTORY_BOTTOM_PAD + FRAME_HISTORY_HEIGHT + HEADER_FOOTER_FONT_SIZE + 2.f * HEADER_LINE_GAP; // Frame history, then x-axis labels
constexpr float ROW_TEXT_PADDING = 5.f;
constexpr float ROW_TEXT_HEIGHT_FRACTION = 0.8f;        // Fractions are of the row height
constexpr float GPU_WHISKER_THICKNESS_FRACTION = 0.15f;
constexpr float GPU_WHISKER_CAP_HEIGHT_FRACTION = 0.7f;
constexpr float ROW_TIMING_RED_SECONDS = 0.003f;        // Row timings go green to red over 0 to this
Rgba8 const ROW_TIMING_FAST_TINT = Rgba8(90, 220, 90);
Rgba8 const ROW_TIMING_SLOW_TINT = Rgba8(255, 90, 90);
Rgba8 const BACKGROUND_TINT = Rgba8(24, 24, 28);         // Dark mode
Rgba8 const TEXT_TINT = Rgba8(225, 225, 225);
Rgba8 const ROW_LINE_TINT = Rgba8(70, 70, 78);
Rgba8 const SECTION_LINE_TINT = Rgba8(130, 130, 140);
Rgba8 const FRAME_HISTORY_GPU_TINT = Rgba8(90, 170, 255);



//----------------------------------------------------------------------------------------------------------------------
static float GetFontSizeToFit(Font const& font, std::string const& text, float fontSize, float maxWidth)
{
    float textWidth = font.GetTextWidth(fontSize, text);
    if (textWidth > maxWidth)
    {
        return fontSize * maxWidth / textWidth;
    }
    return fontSize;
}



//----------------------------------------------------------------------------------------------------------------------
// THE Performance Debug Window
//
PerformanceDebugWindow* g_performanceDebugWindow = nullptr;



//----------------------------------------------------------------------------------------------------------------------
PerformanceDebugWindow::PerformanceDebugWindow(PerformanceDebugWindowConfig const& config) : EngineSubsystem("Performance Debug Window"), m_config(config)
{
    
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::Startup()
{
    std::unique_lock lock(m_mutex);

    m_untexturedVBO = g_renderer->MakeVertexBuffer<Vertex_PCU>();
    m_textVBO = g_renderer->MakeVertexBuffer<Vertex_PCU>();

    if (m_config.m_startOpen)
    {
        OpenWindow();
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::BeginFrame()
{
    std::unique_lock lock(m_mutex);
    if (!m_freezeLog)
    {
        for (PerfSection& ps : m_perfSections)
        {
            for (PerfRow& row : ps.m_perfRows)
            {
                row.m_perfItemData.clear();
            }
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::Update(float)
{
    if (m_wantsToClose)
    {
        m_wantsToClose = false;
        CloseWindow();
    }

    if (g_input && g_input->WasKeyJustPressed(KeyCode::F1))
    {
        OpenWindow();
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::Render() const
{
    // empty, this window needs to wait until all main window rendering is completed
    // Rendering happens on EngineFrameCompleted
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::EndFrame()
{

}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::Shutdown()
{
    std::unique_lock lock(m_mutex);

    g_renderer->ReleaseVertexBuffer(m_textVBO);
    g_renderer->ReleaseVertexBuffer(m_untexturedVBO);

    for (PerfSection& ps : m_perfSections)
    {
        for (PerfRow& row : ps.m_perfRows)
        {
            row.m_perfItemData.clear();
        }
        ps.m_perfRows.clear();
    }
    m_perfSections.clear();

    // CloseWindow also unsubscribes from the window and g_input events. Shutting the window down directly (as this used
    // to) left the g_input key-up subscription pointing at this destroyed subsystem.
    CloseWindow();
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::OpenWindow()
{
    if (m_window)
    {
        m_wantsToClose = false; // Reopened before a pending close happened: keep it open
        return false;
    }

    WindowConfig windowConfig;
    windowConfig.m_windowTitle = "Performance Debug Window";
    windowConfig.m_automaticallyPresent = false;
    windowConfig.m_fillDesktopHeight = true;
    windowConfig.m_startupUserSettings.m_windowMode = WindowMode::Windowed;
    windowConfig.m_startupUserSettings.m_windowedResolution = IntVec2(WINDOW_RESOLUTION_X, WINDOW_RESOLUTION_Y);
    windowConfig.m_startupUserSettings.m_renderResolutionMultiplier = 1.f;

	m_window = WindowUtils::MakeWindow(windowConfig);
    m_window->Startup();

    IntVec2 renderResolution = m_window->GetRenderResolution();
    AABB2 bounds = AABB2(Vec2(IntVec2::ZeroVector), Vec2(renderResolution));

    m_camera = new Camera();
    m_camera->SetOrthoBounds2D(bounds);

    m_window->m_keyUpEvent.SubscribeMethod(this, &PerformanceDebugWindow::HandlePerfWindowKeyUp);
    m_window->m_quit.SubscribeMethod(this, &PerformanceDebugWindow::HandleWindowQuit);
    m_window->m_windowSizeChanged.SubscribeMethod(this, &PerformanceDebugWindow::WindowSizeChanged);

    if (g_input)
    {
        g_input->m_keyUpEvent.SubscribeMethod(this, &PerformanceDebugWindow::HandleMainWindowKeyUp);
    }

    m_lastGpuFrameSeconds = 0.0; // Left over from the last time it was open

    // Costs two GPU queries per draw, so only on while open
    if (g_renderer)
    {
        g_renderer->SetGpuDrawTimingEnabled(true);
    }

    return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::CloseWindow()
{
    if (m_window)
    {
        m_window->m_keyUpEvent.UnsubscribeMethod(this, &PerformanceDebugWindow::HandlePerfWindowKeyUp);
        m_window->m_quit.UnsubscribeMethod(this, &PerformanceDebugWindow::HandleWindowQuit);
        m_window->m_windowSizeChanged.UnsubscribeMethod(this, &PerformanceDebugWindow::WindowSizeChanged);

        if (g_input)
        {
            g_input->m_keyUpEvent.UnsubscribeMethod(this, &PerformanceDebugWindow::HandleMainWindowKeyUp);
        }

        m_window->Shutdown();
        delete m_window;
        m_window = nullptr;

        if (g_renderer)
        {
            g_renderer->SetGpuDrawTimingEnabled(false);
        }
    }

    if (m_camera)
    {
        delete m_camera;
        m_camera = nullptr;
    }

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::LogItem(PerfItemData const& info, int sectionID, int rowID)
{
    std::unique_lock lock(m_mutex);
    if (!m_freezeLog)
    {
        PerfSection* section = FindPerfSection(sectionID);
        ASSERT_OR_DIE(section != nullptr, "Cannot find section to log perf data.")
        if (section)
        {
            ASSERT_OR_DIE(rowID >= 0 && rowID < (int) section->m_perfRows.size(), "Invalid row ID for section");
            section->m_perfRows[rowID].m_perfItemData.push_back(info);
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::LogItem(PerfItemData const& item, Name sectionName, Name rowName)
{
    std::unique_lock lock(m_mutex);
    if (!m_freezeLog)
    {
        PerfSection& section = GetOrCreatePerfSection(sectionName);
        PerfRow& row = GetOrCreatePerfRow(section, rowName);
        row.m_perfItemData.push_back(item);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::UpdateFrameData(PerfFrameData const& info)
{
    std::unique_lock lock(m_mutex);

    double now = info.m_engineFrameEndTime;
    double frameSeconds = MeasureFrameSeconds(now); // While frozen too, so unfreezing doesn't log the whole freeze as one frame

    if (!m_freezeLog)
    {
        m_perfFrameData = info;

        // Once per frame, after all items are logged. First: whiskers are part of the graph's span.
        LogGpuDraws(now);

        if (frameSeconds > 0.0)
        {
            m_averageDeltaSeconds.AddSample(now, frameSeconds);
            AddFrameHistorySample(frameSeconds);
        }

        double graphStart = 0.0, graphEnd = 0.0;
        if (GetGraphTimeBounds(graphStart, graphEnd))
        {
            m_averageGraphSpan.AddSample(now, graphEnd - graphStart);
        }

        for (PerfSection& section : m_perfSections)
        {
            for (PerfRow& row : section.m_perfRows)
            {
                row.m_averageDuration.AddSample(now, GetRowDuration(row));
            }
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
double PerformanceDebugWindow::MeasureFrameSeconds(double now)
{
    // Measured end to end, so a slow frame shows up together with its own rows. The engine clock's delta is the previous frame's.
    double previousFrameEndTime = m_lastFrameEndTime;
    m_lastFrameEndTime = now;

    bool wasStalledByUser = Window::ConsumeFrameStalledByUser(); // Dragging or resizing a window, not a slow frame
    bool isFirstFrame = previousFrameEndTime <= 0.0;
    if (wasStalledByUser || isFirstFrame)
    {
        return 0.0;
    }
    return now - previousFrameEndTime;
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddFrameHistorySample(double frameSeconds)
{
    double gpuSeconds = m_window ? m_lastGpuFrameSeconds : 0.0; // Not measured while closed
    m_frameHistory.push_back({ frameSeconds, gpuSeconds });
    while ((int) m_frameHistory.size() > FRAME_HISTORY_SIZE)
    {
        m_frameHistory.pop_front();
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::LogGpuDraws(double now)
{
    if (!g_renderer)
    {
        return;
    }

    // Only sample results we haven't seen, so a frame read twice isn't counted twice
    int gpuDrawTimingsVersion = g_renderer->GetGpuDrawTimingsVersion();
    if (gpuDrawTimingsVersion == m_lastGpuDrawTimingsVersion)
    {
        return;
    }
    m_lastGpuDrawTimingsVersion = gpuDrawTimingsVersion;

    std::vector<GpuDrawTiming> const& gpuDrawTimings = g_renderer->GetGpuDrawTimings();

    double totalSeconds = 0.0;
    for (GpuDrawTiming const& drawTiming : gpuDrawTimings)
    {
        totalSeconds += drawTiming.m_seconds;
    }
    m_averageGpuFrameSeconds.AddSample(now, totalSeconds);
    m_lastGpuFrameSeconds = totalSeconds;

    // Each row's whisker: the draws labelled with its name
    for (PerfSection& section : m_perfSections)
    {
        for (PerfRow& row : section.m_perfRows)
        {
            row.m_averageGpuSeconds.AddSample(now, GetGpuSecondsForLabel(gpuDrawTimings, row.m_name));
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
double PerformanceDebugWindow::GetGpuSecondsForLabel(std::vector<GpuDrawTiming> const& gpuDrawTimings, Name label)
{
    double seconds = 0.0;
    for (GpuDrawTiming const& drawTiming : gpuDrawTimings)
    {
        if (drawTiming.m_label == label)
        {
            seconds += drawTiming.m_seconds;
        }
    }
    return seconds;
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::GetFrameNumber()
{
    std::unique_lock lock(m_mutex);
    return m_perfFrameData.m_frameNumber;
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::GetOrCreateSectionID(Name sectionName)
{
    std::unique_lock lock(m_mutex);
    PerfSection* existingSection = FindPerfSection(sectionName);
    if (existingSection)
    {
        return existingSection->m_id;
    }

    return CreatePerfSection(sectionName);
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::GetOrCreateRowID(int sectionID, Name rowName)
{
    std::unique_lock lock(m_mutex);
    PerfSection* section = FindPerfSection(sectionID);
    if (!section)
    {
        return -1;
    }

    PerfRow& perfRow = GetOrCreatePerfRow(*section, rowName);
    return perfRow.m_id;
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::EngineFrameCompleted()
{
    std::unique_lock lock(m_mutex);
    if (!m_window)
    {
        return;
    }

    g_renderer->BeginCameraAndWindow(m_camera, m_window);
    g_renderer->ClearScreen(BACKGROUND_TINT);

    VertexBuffer& textVBO = *g_renderer->GetVertexBuffer(m_textVBO);
    VertexBuffer& untexturedVBO = *g_renderer->GetVertexBuffer(m_untexturedVBO);
    textVBO.ClearVerts();
    untexturedVBO.ClearVerts();

    UpdateGraphOutline();

    for (PerfSection const& section : m_perfSections)
    {
        AddUntexturedVertsForSection(untexturedVBO, section);
    }

    // Graph Outline Box
    AABB2 graphOutline;
    GetGraphOutline(graphOutline);
    VertexUtils::AddVertsForWireBox2D(untexturedVBO, graphOutline, GRAPH_OUTLINE_THICKNESS, m_config.m_graphOutlineTint);

    AddUntexturedVertsForFrameHistory(untexturedVBO);

    g_renderer->DrawVertexBuffer(untexturedVBO);

	#if defined(_DEBUG)
	const std::string buildConfiguration = "Debug";
	#else
	const std::string buildConfiguration = "Release";
    #endif

    // Title
    Font const* font = g_renderer->GetDefaultFont();
    if (font)
    {
        // Header spans the window, not just the graph. Two lines: too wide for one at this size.
        IntVec2 renderResolution = m_window->GetRenderResolution();
        float statsY = graphOutline.maxs.y + HEADER_LINE_GAP;
        float titleY = statsY + HEADER_FOOTER_FONT_SIZE + HEADER_LINE_GAP;

		std::string title = StringUtils::StringF("%s Build", buildConfiguration.c_str());
        font->AddVertsForAlignedText2D(textVBO, Vec2(GRAPH_EDGE_PAD, titleY), Vec2(1.f, 1.f), TITLE_FONT_SIZE, title, TEXT_TINT);

        std::string frameNumberText = StringUtils::StringF("Frame:(%i)", m_perfFrameData.m_frameNumber);
        font->AddVertsForAlignedText2D(textVBO, Vec2((float) renderResolution.x - GRAPH_EDGE_PAD, titleY), Vec2(-1.f, 1.f), HEADER_FOOTER_FONT_SIZE, frameNumberText, TEXT_TINT);

        // FPS Counter (1s average, and the slowest frame in that second)
        double averageDeltaSeconds = m_averageDeltaSeconds.GetAverage();
		std::string frameTimeString = Time::GetDisplayString(averageDeltaSeconds);
        double fps = (averageDeltaSeconds > 0.0) ? (1.0 / averageDeltaSeconds) : 0.0;
        std::string worstTimeString = Time::GetDisplayString(m_averageDeltaSeconds.GetMax());
        std::string gpuTimeString = Time::GetDisplayString(m_averageGpuFrameSeconds.GetAverage());
        std::string frameCounterText = StringUtils::StringF("FPS(%.2f) Time(%s) Worst(%s) GPU(%s) Draw(%i)", fps, frameTimeString.c_str(), worstTimeString.c_str(), gpuTimeString.c_str(), g_renderer->GetNumFrameDrawCalls());
        float statsMaxWidth = MathUtils::Max((float) renderResolution.x - 2.f * GRAPH_EDGE_PAD, 1.f);
        float statsFontSize = GetFontSizeToFit(*font, frameCounterText, HEADER_FOOTER_FONT_SIZE, statsMaxWidth);
        font->AddVertsForAlignedText2D(textVBO, Vec2((float) renderResolution.x - GRAPH_EDGE_PAD, statsY), Vec2(-1.f, 1.f), statsFontSize, frameCounterText, TEXT_TINT);

        // X-Axis Frame Time (1s average)
        font->AddVertsForAlignedText2D(textVBO, graphOutline.mins, Vec2(1.f, -1.f), HEADER_FOOTER_FONT_SIZE, "0", TEXT_TINT);
		std::string totalFrameTimeString = Time::GetDisplayString(m_averageGraphSpan.GetAverage());
        font->AddVertsForAlignedText2D(textVBO, graphOutline.GetBottomRight(), Vec2(-1.f, -1.f), HEADER_FOOTER_FONT_SIZE, totalFrameTimeString.c_str(), TEXT_TINT);

        for (PerfSection const& section : m_perfSections)
        {
            AddTextVertsForSection(textVBO, section);
        }

        AddTextVertsForFrameHistory(textVBO);

        font->SetRendererState(*g_renderer);
        g_renderer->DrawVertexBuffer(m_textVBO);
    }

    // Custom present timing, so that the main game window finishes rendering before we display on our secondary window
    g_renderer->Present();
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::HandleMainWindowKeyUp(NamedProperties& args)
{
    static Name s_keyName = "Key";

    std::unique_lock lock(m_mutex);
    unsigned char character = (unsigned char) args.Get(s_keyName, -1);
    if (character == 'F')
    {
        if (m_freezeLog)
        {
			DevConsoleUtils::LogSuccess("Unfroze performance debug window.");
        }
        else
        {
            DevConsoleUtils::LogSuccess("Froze performance debug window.");
        }
        m_freezeLog = !m_freezeLog;
    }
    else if (character == (unsigned char) KeyCode::F1)
    {
        if (!OpenWindow())
        {
            m_window->GiveFocus();
        }
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::HandlePerfWindowKeyUp(NamedProperties& args)
{
    static Name s_keyName = "Key";

    std::unique_lock lock(m_mutex);
    unsigned char character = (unsigned char) args.Get(s_keyName, -1);
    if (character == 'F')
    {
        if (m_freezeLog)
        {
            DevConsoleUtils::LogSuccess("Unfroze performance debug window.");
        }
        else
        {
            DevConsoleUtils::LogSuccess("Froze performance debug window.");
        }
        m_freezeLog = !m_freezeLog;
    }
    else if (character == (unsigned char) KeyCode::Escape)
    {
        // Don't close here: we're inside m_window's own key event broadcast, and closing deletes m_window
        m_wantsToClose = true;
    }

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::WindowSizeChanged(NamedProperties&)
{
    IntVec2 renderResolution = m_window->GetRenderResolution();
    AABB2 bounds = AABB2(Vec2(IntVec2::ZeroVector), Vec2(renderResolution));
    m_camera->SetOrthoBounds2D(bounds);
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::HandleWindowQuit(NamedProperties&)
{
    // Deferred to Update: this runs inside m_window's own quit broadcast, and closing deletes m_window
    m_wantsToClose = true;

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::CountNumRows() const
{
    int numRows = 0;
    for (PerfSection const& section : m_perfSections)
    {
        numRows += (int) section.m_perfRows.size();
    }
    return numRows;
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::CountNumRowsBeforeSection(int sectionID) const
{
    ASSERT_OR_DIE(sectionID < (int) m_perfSections.size(), "Invalid row ID for section");

    int numRows = 0;
    for (int i = 0; i < sectionID; ++i)
    {
        if (i >= sectionID)
        {
            break;
        }
        numRows += (int) m_perfSections[i].m_perfRows.size();
    }
    return numRows;
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddUntexturedVertsForSection(VertexBuffer& untexturedVerts, PerfSection const& section)
{
    VertexUtils::AddVertsForWireBox2D(untexturedVerts, GetSectionOutline(section), GRAPH_SECTION_OUTLINE_THICKNESS, SECTION_LINE_TINT);

    for (PerfRow const& row : section.m_perfRows)
    {
        AddUntexturedVertsForRow(untexturedVerts, section, row);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddTextVertsForSection(VertexBuffer& textVerts, PerfSection const& section)
{
    for (PerfRow const& row : section.m_perfRows)
    {
        AddTextVertsForRow(textVerts, section, row);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddUntexturedVertsForRow(VertexBuffer& untexturedVerts, PerfSection const& section, PerfRow const& row)
{
    AABB2 rowOutline = GetRowOutline(section, row);

    double itemsStart = 0.0, itemsEnd = 0.0;
    GetGraphTimeBounds(itemsStart, itemsEnd);

    // Add items
    float lastItemMaxsX = rowOutline.mins.x;
    Rgba8 lastItemTint = Rgba8::Black;
    for (PerfItemData const& item : row.m_perfItemData)
    {
        float itemStartTimeFraction = (float) MathUtils::GetFractionWithin(item.m_startTime, itemsStart, itemsEnd);
        float itemEndTimeFraction = (float) MathUtils::GetFractionWithin(item.m_endTime, itemsStart, itemsEnd);
        AABB2 itemOutline;
        itemOutline.mins.x = rowOutline.mins.x + rowOutline.GetWidth() * itemStartTimeFraction;
        itemOutline.mins.y = rowOutline.mins.y;
        itemOutline.maxs.x = rowOutline.mins.x + rowOutline.GetWidth() * itemEndTimeFraction;
        itemOutline.maxs.y = rowOutline.maxs.y;

        VertexUtils::AddVertsForAABB2(untexturedVerts, itemOutline, item.m_tint);

        if (itemOutline.maxs.x >= lastItemMaxsX)
        {
            lastItemMaxsX = itemOutline.maxs.x;
            lastItemTint = item.m_tint;
        }
    }

    // GPU whisker: this row's draw time, from the end of its last item. Shows duration, not when the GPU ran it.
    double gpuSeconds = row.m_averageGpuSeconds.GetAverage();
    if (gpuSeconds > 0.0 && !row.m_perfItemData.empty() && itemsEnd > itemsStart)
    {
        float whiskerLength = rowOutline.GetWidth() * (float) (gpuSeconds / (itemsEnd - itemsStart));
        float whiskerMaxsX = MathUtils::Min(lastItemMaxsX + whiskerLength, rowOutline.maxs.x);
        float thickness = MathUtils::Max(1.f, rowOutline.GetHeight() * GPU_WHISKER_THICKNESS_FRACTION);
        float centerY = rowOutline.GetCenter().y;
        float capHalfHeight = rowOutline.GetHeight() * GPU_WHISKER_CAP_HEIGHT_FRACTION * 0.5f;

        AABB2 whiskerLine = AABB2(lastItemMaxsX, centerY - thickness * 0.5f, whiskerMaxsX, centerY + thickness * 0.5f);
        AABB2 whiskerCap = AABB2(whiskerMaxsX - thickness, centerY - capHalfHeight, whiskerMaxsX, centerY + capHalfHeight);
        VertexUtils::AddVertsForAABB2(untexturedVerts, whiskerLine, lastItemTint);
        VertexUtils::AddVertsForAABB2(untexturedVerts, whiskerCap, lastItemTint);
    }

    VertexUtils::AddVertsForWireBox2D(untexturedVerts, rowOutline, GRAPH_ROW_OUTLINE_THICKNESS, ROW_LINE_TINT);
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddTextVertsForRow(VertexBuffer& textVerts, PerfSection const& section, PerfRow const& row)
{
    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }

    AABB2 rowOutline = GetRowOutline(section, row);
    float textHeight = rowOutline.GetHeight() * ROW_TEXT_HEIGHT_FRACTION;

    // Timing (1s average) left of the graph, name right of it
    double averageSeconds = row.m_averageDuration.GetAverage();
    std::string averageDuration = Time::GetDisplayString(averageSeconds);
    float slowFraction = MathUtils::RangeMapClamped((float) averageSeconds, 0.f, ROW_TIMING_RED_SECONDS, 0.f, 1.f);
    Rgba8 timingTint = Rgba8::Lerp(ROW_TIMING_FAST_TINT, ROW_TIMING_SLOW_TINT, slowFraction);
    font->AddVertsForAlignedText2D(textVerts, rowOutline.GetCenterLeft() - Vec2(ROW_TEXT_PADDING, 0.f), Vec2(-1.f, 0.f), textHeight, averageDuration, timingTint);
    font->AddVertsForAlignedText2D(textVerts, rowOutline.GetCenterRight() + Vec2(ROW_TEXT_PADDING, 0.f), Vec2(1.f, 0.f), textHeight, row.m_name.ToString(), TEXT_TINT);
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::GetMaxVisibleHistoryFrames() const
{
    // At least a pixel per frame, otherwise a narrow window could skip over a spike
    return MathUtils::Clamp((int) m_frameHistoryOutline.GetWidth(), 1, FRAME_HISTORY_SIZE);
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::GetFirstVisibleHistoryFrame() const
{
    return MathUtils::Max(0, (int) m_frameHistory.size() - GetMaxVisibleHistoryFrames());
}



//----------------------------------------------------------------------------------------------------------------------
double PerformanceDebugWindow::GetFrameHistoryScaleSeconds() const
{
    // Fits the slowest frame in view, and always the 30 FPS line
    double scaleSeconds = FRAME_SECONDS_30_FPS;
    for (int i = GetFirstVisibleHistoryFrame(); i < (int) m_frameHistory.size(); ++i)
    {
        scaleSeconds = MathUtils::Max(scaleSeconds, m_frameHistory[i].m_frameSeconds);
    }
    return scaleSeconds;
}



//----------------------------------------------------------------------------------------------------------------------
float PerformanceDebugWindow::GetFrameHistoryY(double seconds, double scaleSeconds) const
{
    float heightFraction = MathUtils::Min((float) (seconds / scaleSeconds), 1.f);
    return m_frameHistoryOutline.mins.y + heightFraction * m_frameHistoryOutline.GetHeight();
}



//----------------------------------------------------------------------------------------------------------------------
float PerformanceDebugWindow::GetFrameHistoryBarMinsX(int frameIndex) const
{
    // Newest frame is at the right edge. One past the newest gives the right edge itself.
    float barWidth = m_frameHistoryOutline.GetWidth() / (float) GetMaxVisibleHistoryFrames();
    return m_frameHistoryOutline.maxs.x - barWidth * (float) ((int) m_frameHistory.size() - frameIndex);
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddUntexturedVertsForFrameHistory(VertexBuffer& untexturedVerts) const
{
    double scaleSeconds = GetFrameHistoryScaleSeconds();
    AddVertsForFrameHistoryBars(untexturedVerts, scaleSeconds);
    AddVertsForFrameHistoryReferenceLines(untexturedVerts, scaleSeconds);
    AddVertsForFrameHistoryGpuLine(untexturedVerts, scaleSeconds);
    VertexUtils::AddVertsForWireBox2D(untexturedVerts, m_frameHistoryOutline, GRAPH_OUTLINE_THICKNESS, m_config.m_graphOutlineTint);
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddVertsForFrameHistoryBars(VertexBuffer& untexturedVerts, double scaleSeconds) const
{
    for (int i = GetFirstVisibleHistoryFrame(); i < (int) m_frameHistory.size(); ++i)
    {
        double frameSeconds = m_frameHistory[i].m_frameSeconds;
        float slowFraction = MathUtils::RangeMapClamped((float) frameSeconds, (float) FRAME_SECONDS_60_FPS, (float) FRAME_SECONDS_30_FPS, 0.f, 1.f);
        Rgba8 barTint = Rgba8::Lerp(ROW_TIMING_FAST_TINT, ROW_TIMING_SLOW_TINT, slowFraction);
        AABB2 bar = AABB2(GetFrameHistoryBarMinsX(i), m_frameHistoryOutline.mins.y, GetFrameHistoryBarMinsX(i + 1), GetFrameHistoryY(frameSeconds, scaleSeconds));
        VertexUtils::AddVertsForAABB2(untexturedVerts, bar, barTint);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddVertsForFrameHistoryReferenceLines(VertexBuffer& untexturedVerts, double scaleSeconds) const
{
    float minX = m_frameHistoryOutline.mins.x;
    float maxX = m_frameHistoryOutline.maxs.x;
    float y60 = GetFrameHistoryY(FRAME_SECONDS_60_FPS, scaleSeconds);
    float y30 = GetFrameHistoryY(FRAME_SECONDS_30_FPS, scaleSeconds);
    VertexUtils::AddVertsForLine2D(untexturedVerts, Vec2(minX, y60), Vec2(maxX, y60), FRAME_HISTORY_LINE_THICKNESS, SECTION_LINE_TINT);
    VertexUtils::AddVertsForLine2D(untexturedVerts, Vec2(minX, y30), Vec2(maxX, y30), FRAME_HISTORY_LINE_THICKNESS, SECTION_LINE_TINT);
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddVertsForFrameHistoryGpuLine(VertexBuffer& untexturedVerts, double scaleSeconds) const
{
    // Through the middle of each bar
    float halfBarWidth = 0.5f * (GetFrameHistoryBarMinsX(1) - GetFrameHistoryBarMinsX(0));
    for (int i = GetFirstVisibleHistoryFrame() + 1; i < (int) m_frameHistory.size(); ++i)
    {
        double previousGpuSeconds = m_frameHistory[i - 1].m_gpuSeconds;
        double gpuSeconds = m_frameHistory[i].m_gpuSeconds;
        if (previousGpuSeconds <= 0.0 || gpuSeconds <= 0.0)
        {
            continue; // Not measured
        }

        Vec2 start = Vec2(GetFrameHistoryBarMinsX(i - 1) + halfBarWidth, GetFrameHistoryY(previousGpuSeconds, scaleSeconds));
        Vec2 end = Vec2(GetFrameHistoryBarMinsX(i) + halfBarWidth, GetFrameHistoryY(gpuSeconds, scaleSeconds));
        VertexUtils::AddVertsForLine2D(untexturedVerts, start, end, FRAME_HISTORY_GPU_LINE_THICKNESS, FRAME_HISTORY_GPU_TINT);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddTextVertsForFrameHistory(VertexBuffer& textVerts) const
{
    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }

    AABB2 const& outline = m_frameHistoryOutline;
    double scaleSeconds = GetFrameHistoryScaleSeconds();

    // Scale left of the graph
    float leftX = outline.mins.x - ROW_TEXT_PADDING;
    font->AddVertsForAlignedText2D(textVerts, Vec2(leftX, outline.maxs.y), Vec2(-1.f, -1.f), FRAME_HISTORY_FONT_SIZE, Time::GetDisplayString(scaleSeconds), TEXT_TINT);
    font->AddVertsForAlignedText2D(textVerts, Vec2(leftX, outline.mins.y), Vec2(-1.f, 1.f), FRAME_HISTORY_FONT_SIZE, "0", TEXT_TINT);

    // Reference lines and GPU line right of it. A long spike squashes these together, so drop any that would overlap.
    float rightX = outline.maxs.x + ROW_TEXT_PADDING;
    float y60 = GetFrameHistoryY(FRAME_SECONDS_60_FPS, scaleSeconds);
    float y30 = GetFrameHistoryY(FRAME_SECONDS_30_FPS, scaleSeconds);
    font->AddVertsForAlignedText2D(textVerts, Vec2(rightX, y30), Vec2(1.f, 0.f), FRAME_HISTORY_FONT_SIZE, "30 FPS", TEXT_TINT);
    if (y30 - y60 >= FRAME_HISTORY_FONT_SIZE)
    {
        font->AddVertsForAlignedText2D(textVerts, Vec2(rightX, y60), Vec2(1.f, 0.f), FRAME_HISTORY_FONT_SIZE, "60 FPS", TEXT_TINT);
    }
    if (y60 - outline.mins.y >= 1.5f * FRAME_HISTORY_FONT_SIZE)
    {
        font->AddVertsForAlignedText2D(textVerts, Vec2(rightX, outline.mins.y), Vec2(1.f, 1.f), FRAME_HISTORY_FONT_SIZE, "GPU", FRAME_HISTORY_GPU_TINT);
    }
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 PerformanceDebugWindow::GetSectionOutline(PerfSection const& section) const
{
    int numTotalRows = CountNumRows();
    int numRowsBefore = CountNumRowsBeforeSection(section.m_id);
    float sectionHeightFraction = static_cast<float>(section.m_perfRows.size()) / static_cast<float>(numTotalRows);
    float sectionMinsYFraction = static_cast<float>(numRowsBefore) / static_cast<float>(numTotalRows);

    AABB2 sectionOutline;
    sectionOutline.mins = Vec2(m_graphOutline.mins.x, m_graphOutline.mins.y + m_graphOutline.GetHeight() * sectionMinsYFraction);
    sectionOutline.maxs = Vec2(m_graphOutline.maxs.x, sectionOutline.mins.y + m_graphOutline.GetHeight() * sectionHeightFraction);
    return sectionOutline;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 PerformanceDebugWindow::GetRowOutline(PerfSection const& section, PerfRow const& row) const
{
    AABB2 sectionOutline = GetSectionOutline(section);
    float rowMinsYFraction = static_cast<float>(row.m_id) / static_cast<float>(section.m_perfRows.size());
    float rowHeight = m_graphOutline.GetHeight() / static_cast<float>(CountNumRows());

    AABB2 rowOutline;
    rowOutline.mins = Vec2(sectionOutline.mins.x, sectionOutline.mins.y + sectionOutline.GetHeight() * rowMinsYFraction);
    rowOutline.maxs = Vec2(sectionOutline.maxs.x, rowOutline.mins.y + rowHeight);
    return rowOutline;
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::UpdateGraphOutline()
{
    // Leaves room for row timings and names. Timings use a fixed sample so the graph doesn't shift.
    IntVec2 renderResolution = m_window->GetRenderResolution();
    float graphHeight = (float) renderResolution.y - GRAPH_TOP_PAD - GRAPH_BOTTOM_PAD;
    int numRows = CountNumRows();
    float rowHeight = (numRows > 0) ? graphHeight / (float) numRows : graphHeight;
    float textHeight = rowHeight * ROW_TEXT_HEIGHT_FRACTION;

    float timingTextWidth = 0.f;
    float nameTextWidth = 0.f;
    Font const* font = g_renderer->GetDefaultFont();
    if (font)
    {
        timingTextWidth = MathUtils::Max(font->GetTextWidth(textHeight, "000.0 us"), font->GetTextWidth(FRAME_HISTORY_FONT_SIZE, "000.0 ms"));
        nameTextWidth = font->GetTextWidth(FRAME_HISTORY_FONT_SIZE, "60 FPS");
        for (PerfSection const& section : m_perfSections)
        {
            for (PerfRow const& row : section.m_perfRows)
            {
                nameTextWidth = MathUtils::Max(nameTextWidth, font->GetTextWidth(textHeight, row.m_name.ToString()));
            }
        }
    }

    float minX = GRAPH_EDGE_PAD + timingTextWidth + ROW_TEXT_PADDING;
    float maxX = (float) renderResolution.x - GRAPH_EDGE_PAD - nameTextWidth - ROW_TEXT_PADDING;
    maxX = MathUtils::Max(maxX, minX + 1.f); // Window too narrow
    float maxY = MathUtils::Max((float) renderResolution.y - GRAPH_TOP_PAD, GRAPH_BOTTOM_PAD + 1.f); // Window too short
    m_graphOutline = AABB2(minX, GRAPH_BOTTOM_PAD, maxX, maxY);
    m_frameHistoryOutline = AABB2(minX, FRAME_HISTORY_BOTTOM_PAD, maxX, FRAME_HISTORY_BOTTOM_PAD + FRAME_HISTORY_HEIGHT);
}



//----------------------------------------------------------------------------------------------------------------------
PerfSection* PerformanceDebugWindow::FindPerfSection(int sectionID)
{
    for (PerfSection& ps : m_perfSections)
    {
        if (ps.m_id == sectionID)
        {
            return &ps;
        }
    }
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
PerfSection* PerformanceDebugWindow::FindPerfSection(Name sectionName)
{
    for (PerfSection& ps : m_perfSections)
    {
        if (ps.m_name == sectionName)
        {
            return &ps;
        }
    }
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
PerfSection& PerformanceDebugWindow::GetOrCreatePerfSection(Name sectionName)
{
    PerfSection* perfSection = FindPerfSection(sectionName);
    if (perfSection)
    {
        return *perfSection;
    }

    int sectionID = CreatePerfSection(sectionName);
    return *FindPerfSection(sectionID);
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::CreatePerfSection(Name name)
{
    PerfSection section;
    section.m_name = name;
    // The ID doubles as the index into m_perfSections (see CountNumRowsBeforeSection), so it must match it. It was a
    // static counter, which kept counting after the sections were cleared.
    section.m_id = (int) m_perfSections.size();
    m_perfSections.emplace_back(section);
    return section.m_id;
}



//----------------------------------------------------------------------------------------------------------------------
PerfRow* PerformanceDebugWindow::FindPerfRow(PerfSection& section, int rowID)
{
    if (rowID < (int) section.m_perfRows.size())
    {
        return &section.m_perfRows[rowID];
    }
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
PerfRow* PerformanceDebugWindow::FindPerfRow(PerfSection& section, Name rowName)
{
    for (PerfRow& ps : section.m_perfRows)
    {
        if (ps.m_name == rowName)
        {
            return &ps;
        }
    }
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
PerfRow& PerformanceDebugWindow::GetOrCreatePerfRow(PerfSection& section, Name rowName)
{
    PerfRow* perfRow= FindPerfRow(section, rowName);
    if (perfRow)
    {
        return *perfRow;
    }

    int rowId = CreatePerfRow(section, rowName);
    return section.m_perfRows[rowId];
}



//----------------------------------------------------------------------------------------------------------------------
int PerformanceDebugWindow::CreatePerfRow(PerfSection& section, Name rowName)
{
    PerfRow newRow;
    newRow.m_name = rowName;
    newRow.m_id = (int) section.m_perfRows.size();
    section.m_perfRows.push_back(newRow);
    return newRow.m_id;
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::GetGraphOutline(AABB2& out_outline) const
{
    out_outline = m_graphOutline;
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::GetItemFrameBounds(double& out_earliestStart, double& out_latestEnd) const
{
    bool foundAny = false;
    out_earliestStart = DBL_MAX;
    out_latestEnd = 0.0;
    for (auto& section : m_perfSections)
    {
        for (auto& row : section.m_perfRows)
        {
            for (auto& item : row.m_perfItemData)
            {
                out_earliestStart = MathUtils::Min(out_earliestStart, item.m_startTime);
                out_latestEnd = MathUtils::Max(out_latestEnd, item.m_endTime);
                foundAny = true;
            }
        }
    }

    if (!foundAny)
    {
        out_earliestStart = 0.0;
        out_latestEnd = 0.0;
    }
    return foundAny;
}



//----------------------------------------------------------------------------------------------------------------------
bool PerformanceDebugWindow::GetGraphTimeBounds(double& out_start, double& out_end) const
{
    if (!GetItemFrameBounds(out_start, out_end))
    {
        return false;
    }

    // Whisker end: last item end + GPU time
    for (PerfSection const& section : m_perfSections)
    {
        for (PerfRow const& row : section.m_perfRows)
        {
            double gpuSeconds = row.m_averageGpuSeconds.GetAverage();
            if (gpuSeconds <= 0.0 || row.m_perfItemData.empty())
            {
                continue;
            }

            double lastItemEnd = 0.0;
            for (PerfItemData const& item : row.m_perfItemData)
            {
                lastItemEnd = MathUtils::Max(lastItemEnd, item.m_endTime);
            }
            out_end = MathUtils::Max(out_end, lastItemEnd + gpuSeconds);
        }
    }
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
double PerformanceDebugWindow::GetRowDuration(PerfRow const& row)
{
    double duration = 0.0;
    for (PerfItemData const& item : row.m_perfItemData)
    {
        duration += item.m_endTime - item.m_startTime;
    }
    return duration;
}



//----------------------------------------------------------------------------------------------------------------------
void PerfRollingAverage::AddSample(double time, double value)
{
    m_samples.push_back({ time, value });
    m_sum += value;

    while (!m_samples.empty() && m_samples.front().m_time < time - WINDOW_SECONDS)
    {
        m_sum -= m_samples.front().m_value;
        m_samples.pop_front();
    }
}



//----------------------------------------------------------------------------------------------------------------------
double PerfRollingAverage::GetAverage() const
{
    if (m_samples.empty())
    {
        return 0.0;
    }
    return m_sum / (double) m_samples.size();
}



//----------------------------------------------------------------------------------------------------------------------
double PerfRollingAverage::GetMax() const
{
    double maxValue = 0.0;
    for (PerfTimedSample const& sample : m_samples)
    {
        maxValue = MathUtils::Max(maxValue, sample.m_value);
    }
    return maxValue;
}
