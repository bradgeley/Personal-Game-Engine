// Bradley Christensen - 2022-2026
#pragma once
#include "DevConsoleLine.h"
#include "Engine/Renderer/RendererUtils.h"
#include <cstdio>
#include <string>
#include <vector>



struct AABB2;



//----------------------------------------------------------------------------------------------------------------------
class DevConsoleLog
{
public:

    void Startup();
    void Shutdown();

    // Mirrors every line added from now on into a file (truncated), flushed per line so it survives a crash
    bool OpenLogFile(std::string const& filepath);
    FILE* GetLogFile() const { return m_logFile; }

    void AddLine(DevConsoleLine const& line);
    void RenderToBox(AABB2 const& box) const;
    void Scroll(int scrollAmount);
    void ScrollToTop();
    void ScrollToBottom();
    void SetNumLines(float numLines);
    void Clear();

protected:

    float m_numLines = 20.5f;
    float m_scrollOffset = 0.f;
    std::vector<DevConsoleLine> m_log;
    VertexBufferID m_vbo = RendererUtils::InvalidID;
    FILE* m_logFile = nullptr;
};
