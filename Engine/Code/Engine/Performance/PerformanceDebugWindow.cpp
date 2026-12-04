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
constexpr float GRAPH_LEFT_EDGE_PAD = 75.f;
constexpr float GRAPH_OUTLINE_THICKNESS = 1.f;
constexpr float GRAPH_SECTION_OUTLINE_THICKNESS = 1.f;
constexpr float GRAPH_ROW_OUTLINE_THICKNESS = 0.25f;
constexpr float TITLE_FONT_SIZE = 25.f;
constexpr float FPS_COUNTER_FONT_SIZE = 0.75f * TITLE_FONT_SIZE;
constexpr float SECTION_NAME_FONT_SIZE = 25.f;
constexpr float SECTION_NAME_PADDING = 5.f;
constexpr float ROW_NAME_PADDING = 5.f;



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
    }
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
    g_renderer->ClearScreen(Rgba8::LightGray);

    VertexBuffer& textVBO = *g_renderer->GetVertexBuffer(m_textVBO);
    VertexBuffer& untexturedVBO = *g_renderer->GetVertexBuffer(m_untexturedVBO);
    textVBO.ClearVerts();
    untexturedVBO.ClearVerts();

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
		std::string title = StringUtils::StringF("%s Build", buildConfiguration.c_str());
        font->AddVertsForAlignedText2D(textVBO, graphOutline.GetTopLeft(), Vec2(1.f, 1.f), TITLE_FONT_SIZE, title, Rgba8::Black);

        // FPS Counter
		std::string frameTimeString = Time::GetDisplayString(m_perfFrameData.m_actualDeltaSeconds);
        double fps = (m_perfFrameData.m_actualDeltaSeconds > 0.0) ? (1.0 / m_perfFrameData.m_actualDeltaSeconds) : 0.0; // First frame has 0 delta
        std::string frameCounterText = StringUtils::StringF("Frame:(%i) FPS(%.2f) Time(%s) Draw(%i)", m_perfFrameData.m_frameNumber, fps, frameTimeString.c_str(), g_renderer->GetNumFrameDrawCalls());
        font->AddVertsForAlignedText2D(textVBO, graphOutline.maxs, Vec2(-1.f, 1.f), FPS_COUNTER_FONT_SIZE, frameCounterText, Rgba8::Black);

        // X-Axis Frame Time
        double frameStart = 0.0, frameEnd = 0.0;
        GetItemFrameBounds(frameStart, frameEnd);
        font->AddVertsForAlignedText2D(textVBO, graphOutline.mins, Vec2(1.f, -1.f), FPS_COUNTER_FONT_SIZE, "0", Rgba8::Black);
		std::string totalFrameTimeString = Time::GetDisplayString(frameEnd - frameStart);
        font->AddVertsForAlignedText2D(textVBO, graphOutline.GetBottomRight(), Vec2(-1.f, -1.f), FPS_COUNTER_FONT_SIZE, totalFrameTimeString.c_str(), Rgba8::Black);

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
    // Section outline
    AABB2 graphOutline;
    GetGraphOutline(graphOutline);
    int numTotalRows = CountNumRows();
    int numRowsBefore = CountNumRowsBeforeSection(section.m_id);
    float sectionHeightFraction = static_cast<float>(section.m_perfRows.size()) / static_cast<float>(numTotalRows);
    float sectionMinsYFraction = static_cast<float>(numRowsBefore) / static_cast<float>(numTotalRows);
    AABB2 sectionOutline;
    sectionOutline.mins = Vec2(graphOutline.mins.x, graphOutline.mins.y + graphOutline.GetHeight() * sectionMinsYFraction);
    sectionOutline.maxs = Vec2(graphOutline.maxs.x, sectionOutline.mins.y + graphOutline.GetHeight() * sectionHeightFraction);
    VertexUtils::AddVertsForWireBox2D(untexturedVerts, sectionOutline, GRAPH_SECTION_OUTLINE_THICKNESS, Rgba8::Black);

    for (PerfRow const& row : section.m_perfRows)
    {
        AddUntexturedVertsForRow(untexturedVerts, section, row);
    }
}





//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddTextVertsForSection(VertexBuffer& textVerts, PerfSection const& section)
{
    UNUSED(textVerts);
    UNUSED(section);

    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }

    int numTotalRows = CountNumRows();
    int numRowsBefore = CountNumRowsBeforeSection(section.m_id);
    AABB2 graphOutline;
    GetGraphOutline(graphOutline);
    float sectionHeightFraction = static_cast<float>(section.m_perfRows.size()) / static_cast<float>(numTotalRows);
    float sectionMinsYFraction = static_cast<float>(numRowsBefore) / static_cast<float>(numTotalRows);
    AABB2 sectionOutline;
    sectionOutline.mins = Vec2(graphOutline.mins.x, graphOutline.mins.y + graphOutline.GetHeight() * sectionMinsYFraction);
    sectionOutline.maxs = Vec2(graphOutline.maxs.x, sectionOutline.mins.y + graphOutline.GetHeight() * sectionHeightFraction);

    font->AddVertsForAlignedText2D(textVerts, sectionOutline.GetCenterLeft() - Vec2(SECTION_NAME_PADDING, 0.f), Vec2(-1, 0), SECTION_NAME_FONT_SIZE, section.m_name.ToString());

    for (PerfRow const& row : section.m_perfRows)
    {
        AddTextVertsForRow(textVerts, section, row);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddUntexturedVertsForRow(VertexBuffer& untexturedVerts, PerfSection const& section, PerfRow const& row)
{
    // Row outline
    int numTotalRows = CountNumRows();
    int numRowsBefore = CountNumRowsBeforeSection(section.m_id);
    AABB2 graphOutline;
    GetGraphOutline(graphOutline);

    float sectionHeightFraction = static_cast<float>(section.m_perfRows.size()) / static_cast<float>(numTotalRows);
    float sectionMinsYFraction = static_cast<float>(numRowsBefore) / static_cast<float>(numTotalRows);

    AABB2 sectionOutline;
    sectionOutline.mins = Vec2(graphOutline.mins.x, graphOutline.mins.y + graphOutline.GetHeight() * sectionMinsYFraction);
    sectionOutline.maxs = Vec2(graphOutline.maxs.x, sectionOutline.mins.y + graphOutline.GetHeight() * sectionHeightFraction);

    float rowMinsYFraction = static_cast<float>(row.m_id) / static_cast<float>(section.m_perfRows.size());
    float rowHeight = 1.f / numTotalRows * graphOutline.GetHeight();

    AABB2 rowOutline;
    rowOutline.mins = Vec2(sectionOutline.mins.x, sectionOutline.mins.y + sectionOutline.GetHeight() * rowMinsYFraction);
    rowOutline.maxs = Vec2(graphOutline.maxs.x, rowOutline.mins.y + rowHeight);

    double itemsStart = 0.0, itemsEnd = 0.0;
    GetItemFrameBounds(itemsStart, itemsEnd);

    // Add items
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
    }

    VertexUtils::AddVertsForWireBox2D(untexturedVerts, rowOutline, GRAPH_ROW_OUTLINE_THICKNESS, Rgba8::Black);
}



//----------------------------------------------------------------------------------------------------------------------
void PerformanceDebugWindow::AddTextVertsForRow(VertexBuffer& textVerts, PerfSection const& section, PerfRow const& row)
{
    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }

    // Row outline
    int numTotalRows = CountNumRows();
    int numRowsBefore = CountNumRowsBeforeSection(section.m_id);
    AABB2 graphOutline;
    GetGraphOutline(graphOutline);

    float sectionHeightFraction = static_cast<float>(section.m_perfRows.size()) / static_cast<float>(numTotalRows);
    float sectionMinsYFraction = static_cast<float>(numRowsBefore) / static_cast<float>(numTotalRows);

    AABB2 sectionOutline;
    sectionOutline.mins = Vec2(graphOutline.mins.x, graphOutline.mins.y + graphOutline.GetHeight() * sectionMinsYFraction);
    sectionOutline.maxs = Vec2(graphOutline.maxs.x, sectionOutline.mins.y + graphOutline.GetHeight() * sectionHeightFraction);

    float rowMinsYFraction = static_cast<float>(row.m_id) / static_cast<float>(section.m_perfRows.size());
    float rowHeight = 1.f / numTotalRows * graphOutline.GetHeight();

    AABB2 rowOutline;
    rowOutline.mins = Vec2(sectionOutline.mins.x, sectionOutline.mins.y + sectionOutline.GetHeight() * rowMinsYFraction);
    rowOutline.maxs = Vec2(graphOutline.maxs.x, rowOutline.mins.y + rowHeight);

    double itemsStart = 0.0, itemsEnd = 0.0;
    GetItemFrameBounds(itemsStart, itemsEnd);

    // Add items
    for (PerfItemData const& item : row.m_perfItemData)
    {
        float itemStartTimeFraction = (float) MathUtils::GetFractionWithin(item.m_startTime, itemsStart, itemsEnd);
        float itemEndTimeFraction = (float) MathUtils::GetFractionWithin(item.m_endTime, itemsStart, itemsEnd);
        AABB2 itemOutline;
        itemOutline.mins.x = rowOutline.mins.x + rowOutline.GetWidth() * itemStartTimeFraction;
        itemOutline.mins.y = rowOutline.mins.y;
        itemOutline.maxs.x = rowOutline.mins.x + rowOutline.GetWidth() * itemEndTimeFraction;
        itemOutline.maxs.y = rowOutline.maxs.y;

		double itemDuration = item.m_endTime - item.m_startTime;
        std::string duration = Time::GetDisplayString(itemDuration);
        font->AddVertsForAlignedText2D(textVerts, rowOutline.GetCenterLeft(), Vec2(1.f, 0.f), itemOutline.GetHeight(), duration.c_str());
    }

    font->AddVertsForAlignedText2D(textVerts, rowOutline.GetCenterRight() - Vec2(ROW_NAME_PADDING, 0.f), Vec2(-1.f, 0.f), rowOutline.GetHeight() * 0.8f, row.m_name.ToString());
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
    IntVec2 renderResolution = m_window->GetRenderResolution();
    out_outline = AABB2(GRAPH_LEFT_EDGE_PAD, GRAPH_EDGE_PAD, renderResolution.x - GRAPH_EDGE_PAD, renderResolution.y - GRAPH_EDGE_PAD);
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
