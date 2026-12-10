// Bradley Christensen - 2022-2026
#include "PerformanceDebugWindow.h"
#include "Engine/Assets/Font.h"
#include "Engine/Core/EngineCommon.h"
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
constexpr float TITLE_FONT_SIZE = 25.f;
constexpr float FPS_COUNTER_FONT_SIZE = 0.75f * TITLE_FONT_SIZE;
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
constexpr float MIN_BAR_LUMINANCE = 110.f;              // 0-255. Darker system tints are lightened to show on the background



//----------------------------------------------------------------------------------------------------------------------
// Blends dark tints toward white just enough to reach MIN_BAR_LUMINANCE, keeping their hue
static Rgba8 GetVisibleBarTint(Rgba8 const& tint)
{
    float luminance = 0.299f * tint.r + 0.587f * tint.g + 0.114f * tint.b;
    if (luminance >= MIN_BAR_LUMINANCE)
    {
        return tint;
    }
    float towardWhite = (MIN_BAR_LUMINANCE - luminance) / (255.f - luminance);
    return Rgba8::Lerp(tint, Rgba8::White, towardWhite);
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
    if (!m_freezeLog)
    {
        m_perfFrameData = info;

        // Once per frame, after all items are logged
        double now = info.m_engineFrameEndTime;
        if (info.m_actualDeltaSeconds > 0.0) // First frame has 0 delta
        {
            m_averageDeltaSeconds.AddSample(now, info.m_actualDeltaSeconds);
        }

        // First: whiskers are part of the graph's span
        LogGpuDraws(now);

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
        // Header spans the window, not just the graph
        IntVec2 renderResolution = m_window->GetRenderResolution();
        float headerY = (float) renderResolution.y - GRAPH_EDGE_PAD;

		std::string title = StringUtils::StringF("%s Build", buildConfiguration.c_str());
        font->AddVertsForAlignedText2D(textVBO, Vec2(GRAPH_EDGE_PAD, headerY), Vec2(1.f, 1.f), TITLE_FONT_SIZE, title, TEXT_TINT);

        // FPS Counter (1s average)
        double averageDeltaSeconds = m_averageDeltaSeconds.GetAverage();
		std::string frameTimeString = Time::GetDisplayString(averageDeltaSeconds);
        double fps = (averageDeltaSeconds > 0.0) ? (1.0 / averageDeltaSeconds) : 0.0;
        std::string gpuTimeString = Time::GetDisplayString(m_averageGpuFrameSeconds.GetAverage());
        std::string frameCounterText = StringUtils::StringF("Frame:(%i) FPS(%.2f) Time(%s) GPU(%s) Draw(%i)", m_perfFrameData.m_frameNumber, fps, frameTimeString.c_str(), gpuTimeString.c_str(), g_renderer->GetNumFrameDrawCalls());
        font->AddVertsForAlignedText2D(textVBO, Vec2((float) renderResolution.x - GRAPH_EDGE_PAD, headerY), Vec2(-1.f, 1.f), FPS_COUNTER_FONT_SIZE, frameCounterText, TEXT_TINT);

        // X-Axis Frame Time (1s average)
        font->AddVertsForAlignedText2D(textVBO, graphOutline.mins, Vec2(1.f, -1.f), FPS_COUNTER_FONT_SIZE, "0", TEXT_TINT);
		std::string totalFrameTimeString = Time::GetDisplayString(m_averageGraphSpan.GetAverage());
        font->AddVertsForAlignedText2D(textVBO, graphOutline.GetBottomRight(), Vec2(-1.f, -1.f), FPS_COUNTER_FONT_SIZE, totalFrameTimeString.c_str(), TEXT_TINT);

        for (PerfSection const& section : m_perfSections)
        {
            AddTextVertsForSection(textVBO, section);
        }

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

        Rgba8 itemTint = GetVisibleBarTint(item.m_tint);
        VertexUtils::AddVertsForAABB2(untexturedVerts, itemOutline, itemTint);

        if (itemOutline.maxs.x >= lastItemMaxsX)
        {
            lastItemMaxsX = itemOutline.maxs.x;
            lastItemTint = itemTint;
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
    float graphHeight = (float) renderResolution.y - 2.f * GRAPH_EDGE_PAD;
    int numRows = CountNumRows();
    float rowHeight = (numRows > 0) ? graphHeight / (float) numRows : graphHeight;
    float textHeight = rowHeight * ROW_TEXT_HEIGHT_FRACTION;

    float timingTextWidth = 0.f;
    float nameTextWidth = 0.f;
    Font const* font = g_renderer->GetDefaultFont();
    if (font)
    {
        timingTextWidth = font->GetTextWidth(textHeight, "000.0 us");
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
    m_graphOutline = AABB2(minX, GRAPH_EDGE_PAD, maxX, (float) renderResolution.y - GRAPH_EDGE_PAD);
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
