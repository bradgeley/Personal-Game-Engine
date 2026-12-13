// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/EngineSubsystem.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Rgba8.h"
#include "Engine/Renderer/RendererUtils.h"
#include <deque>
#include <mutex>
#include <vector>



class Camera;
class System;
class VertexBuffer;
class Window;
struct NamedProperties;
struct GpuDrawTiming;



//----------------------------------------------------------------------------------------------------------------------
// THE Performance Debug Window (System)
//
extern class PerformanceDebugWindow* g_performanceDebugWindow;



//----------------------------------------------------------------------------------------------------------------------
struct PerformanceDebugWindowConfig
{
    bool  m_startOpen        = false;
    Rgba8 m_graphOutlineTint = Rgba8(130, 130, 140);
};



//----------------------------------------------------------------------------------------------------------------------
// A single point of data, drawn in a PerfRow
struct PerfItemData
{
    double   m_startTime     = 0.f;
    double   m_endTime       = 0.f;
    Rgba8    m_tint          = Rgba8::White;
};



//----------------------------------------------------------------------------------------------------------------------
struct PerfTimedSample
{
    double m_time   = 0.0;
    double m_value  = 0.0;
};



//----------------------------------------------------------------------------------------------------------------------
// Average of the values added over the last WINDOW_SECONDS
struct PerfRollingAverage
{
    static constexpr double WINDOW_SECONDS = 1.0;

    void AddSample(double time, double value);
    double GetAverage() const;
    double GetMax() const;

protected:

    std::deque<PerfTimedSample> m_samples;
    double                      m_sum = 0.0;
};



//----------------------------------------------------------------------------------------------------------------------
// A row of the performance graph, can be either a thread or something like an ecs system, or group of systems.
struct PerfRow
{
    Name m_name                 = "Unnamed Perf Row";

protected:

    int                         m_id;
    std::vector<PerfItemData>   m_perfItemData;
    PerfRollingAverage          m_averageDuration;      // Of the row's per-frame total
    PerfRollingAverage          m_averageGpuSeconds;    // Of the row's per-frame GPU draw time (whisker length)

    friend class PerformanceDebugWindow;
};



//----------------------------------------------------------------------------------------------------------------------
// A section of the performance graph, which encapsulates multiple rows
struct PerfSection
{
    Name m_name             = "Unnamed Perf Section";

protected:

    int                     m_id;
    std::vector<PerfRow>    m_perfRows;

    friend class PerformanceDebugWindow;
};



//----------------------------------------------------------------------------------------------------------------------
// Data about the frame as a whole
struct PerfFrameData
{
    int      m_frameNumber           = 0;
    double   m_engineFrameEndTime    = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
// One frame in the scrolling history graph
struct PerfFrameHistorySample
{
    double m_frameSeconds   = 0.0;
    double m_gpuSeconds     = 0.0;
};



//----------------------------------------------------------------------------------------------------------------------
class PerformanceDebugWindow : public EngineSubsystem
{
public:

    explicit PerformanceDebugWindow(PerformanceDebugWindowConfig const& config);

    void Startup() override;
    void BeginFrame() override;
    void Update(float deltaSeconds) override;
    void Render() const override;
    void EndFrame() override;
    void Shutdown() override;

    bool OpenWindow();
    bool CloseWindow();

    void LogItem(PerfItemData const& item, int sectionID, int rowID);
    void LogItem(PerfItemData const& item, Name sectionName, Name rowName);
    void UpdateFrameData(PerfFrameData const& info);
    int GetFrameNumber();

    int GetOrCreateSectionID(Name sectionName);
    int GetOrCreateRowID(int sectionID, Name rowName);

    void EngineFrameCompleted();

public:

    bool HandleMainWindowKeyUp(NamedProperties& args);
    bool HandlePerfWindowKeyUp(NamedProperties& args);
    bool WindowSizeChanged(NamedProperties& args);
    bool HandleWindowQuit(NamedProperties& args);

private:

    // Internal functions, not mutex guarded
    int CountNumRows() const;
    int CountNumRowsBeforeSection(int sectionID) const;

    void AddUntexturedVertsForSection(VertexBuffer& untexturedVerts, PerfSection const& section);
    void AddTextVertsForSection(VertexBuffer& textVerts, PerfSection const& section);

    void AddUntexturedVertsForRow(VertexBuffer& untexturedVerts, PerfSection const& section, PerfRow const& row);
    void AddTextVertsForRow(VertexBuffer& textVerts, PerfSection const& section, PerfRow const& row);

    PerfSection* FindPerfSection(int sectionID);
    PerfSection* FindPerfSection(Name sectionName);
    PerfSection& GetOrCreatePerfSection(Name sectionName);
    int CreatePerfSection(Name name);

    PerfRow* FindPerfRow(PerfSection& section, int rowID);
    PerfRow* FindPerfRow(PerfSection& section, Name rowName);
    PerfRow& GetOrCreatePerfRow(PerfSection& section, Name rowName);
    int CreatePerfRow(PerfSection& section, Name rowName);

    // Scrolling graph of recent frame times, along the bottom of the window
    void AddUntexturedVertsForFrameHistory(VertexBuffer& untexturedVerts) const;
    void AddVertsForFrameHistoryBars(VertexBuffer& untexturedVerts, double scaleSeconds) const;
    void AddVertsForFrameHistoryReferenceLines(VertexBuffer& untexturedVerts, double scaleSeconds) const;
    void AddVertsForFrameHistoryGpuLine(VertexBuffer& untexturedVerts, double scaleSeconds) const;
    void AddTextVertsForFrameHistory(VertexBuffer& textVerts) const;
    double MeasureFrameSeconds(double now); // Once per frame. 0 if the frame shouldn't be logged.
    void AddFrameHistorySample(double frameSeconds);
    int GetMaxVisibleHistoryFrames() const;
    int GetFirstVisibleHistoryFrame() const;
    float GetFrameHistoryY(double seconds, double scaleSeconds) const;
    float GetFrameHistoryBarMinsX(int frameIndex) const;
    double GetFrameHistoryScaleSeconds() const; // Frame time at the top of the graph

    void UpdateGraphOutline(); // Once per render. Also the frame history's outline
    void GetGraphOutline(AABB2& out_outline) const;
    AABB2 GetSectionOutline(PerfSection const& section) const;
    AABB2 GetRowOutline(PerfSection const& section, PerfRow const& row) const;
    // Earliest start and latest end of all logged items. Doubles: timestamps are seconds since startup, and floats lose
    // sub-millisecond precision after ~30 minutes. Returns false if nothing has been logged.
    bool GetItemFrameBounds(double& out_earliestStart, double& out_latestEnd) const;
    // Item bounds widened to fit the whiskers
    bool GetGraphTimeBounds(double& out_start, double& out_end) const;
    static double GetRowDuration(PerfRow const& row);

    // Fills the whiskers and GPU total from the renderer
    void LogGpuDraws(double now);
    static double GetGpuSecondsForLabel(std::vector<GpuDrawTiming> const& gpuDrawTimings, Name label);

protected:

    std::mutex m_mutex;

    PerformanceDebugWindowConfig m_config;

    std::vector<PerfSection> m_perfSections;

    PerfFrameData m_perfFrameData;
    PerfRollingAverage m_averageDeltaSeconds;
    PerfRollingAverage m_averageGraphSpan;
    PerfRollingAverage m_averageGpuFrameSeconds;
    int m_lastGpuDrawTimingsVersion = 0;
    double m_lastFrameEndTime = 0.0;
    double m_lastGpuFrameSeconds = 0.0;             // Latest result, which is a few frames behind
    std::deque<PerfFrameHistorySample> m_frameHistory; // Oldest first

    Window* m_window = nullptr;
    Camera* m_camera = nullptr;
    AABB2 m_graphOutline;
    AABB2 m_frameHistoryOutline;

    VertexBufferID m_untexturedVBO = RendererUtils::InvalidID;
    VertexBufferID m_textVBO = RendererUtils::InvalidID;

    // If true, freezes all logging so you can inspect 1 frame indefinitely
    bool m_freezeLog = false;

    // Set by the perf window's own event handlers. The window can't be closed (deleted) from inside its own event
    // broadcast, so Update closes it afterwards.
    bool m_wantsToClose = false;
};