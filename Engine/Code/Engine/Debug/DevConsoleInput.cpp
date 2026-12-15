// Bradley Christensen - 2022-2026
#include "DevConsoleInput.h"
#include "DevConsoleLog.h"
#include "Engine/Assets/Font.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Window/Window.h"
#include "Engine/Debug/DevConsole.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Core/StringUtils.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif 



const std::string LINE_PREFIX = " > ";



//----------------------------------------------------------------------------------------------------------------------
// Draws the typed line for a command with known args: each arg is tinted red if it doesn't parse as its arg's type (or
// matches no arg), and the args not typed yet are listed after the line in the hint tint, e.g. "seed:UInt"
// pieces is the line split on spaces after its leading spaces are trimmed, empty pieces included, so each piece's char
// index can be counted back up from numLeadingSpaces
static void AddVertsForCommandLine(VertexBuffer& vbo, Font const& font, AABB2 const& box, std::string const& line, Strings const& pieces, int numLeadingSpaces, DevConsoleCommandInfo const& info, Rgba8 const& hintTint)
{
    float cellHeight = box.GetHeight();
    std::string prefixedLine = LINE_PREFIX + line;
    int prefixSize = (int) LINE_PREFIX.size();
    Rgba8 errorTint = g_devConsole->GetConfig().m_errorTint;
    int numArgs = (int) info.m_argNames.size();
    std::vector<bool> isArgTyped(numArgs, false);

    font.AddVertsForText2D(vbo, box.mins, cellHeight, LINE_PREFIX, Rgba8::White);

    int charIndex = numLeadingSpaces;
    int fragmentIndex = -1;
    for (std::string const& fragmentText : pieces)
    {
        int fragmentStartIndex = charIndex;
        charIndex += (int) fragmentText.size() + 1; // +1 for the space it was split on
        if (fragmentText.empty())
        {
            continue;
        }
        ++fragmentIndex;
        Rgba8 tint = Rgba8::White;

        // Fragment 0 is the command name. The rest are args, matched the same way as DevConsole::OnCommandEnteredEvent
        if (fragmentIndex > 0)
        {
            int argIndex = -1;
            std::string argValue;
            size_t equalsIndex = fragmentText.find('=');
            if (equalsIndex == std::string::npos)
            {
                argIndex = fragmentIndex - 1;
                argValue = fragmentText;
            }
            else
            {
                argIndex = info.GetArgIndex(fragmentText.substr(0, equalsIndex));
                argValue = fragmentText.substr(equalsIndex + 1);
            }

            if (argIndex < 0 || argIndex >= numArgs)
            {
                tint = errorTint;
            }
            else
            {
                isArgTyped[argIndex] = true;

                // An empty value after "name=" is still being typed, so it isn't wrong yet
                if (!argValue.empty() && !DevConsoleCommandInfo::IsValidArgValue(argValue, info.m_argTypes[argIndex]))
                {
                    tint = errorTint;
                }
            }
        }

        Vec2 fragmentMins = box.mins;
        fragmentMins.x += font.GetOffsetXOfCharIndex(prefixedLine, fragmentStartIndex + prefixSize, cellHeight);
        font.AddVertsForText2D(vbo, fragmentMins, cellHeight, fragmentText, tint);
    }

    std::string hint;
    for (int argIndex = 0; argIndex < numArgs; ++argIndex)
    {
        if (isArgTyped[argIndex])
        {
            continue;
        }

        if (!hint.empty() || (!line.empty() && line.back() != ' '))
        {
            hint += ' ';
        }
        hint += info.m_argNames[argIndex].ToString();

        // Strings and Names are what you'd assume an arg is, so only call out the other types
        DevConsoleArgType argType = info.m_argTypes[argIndex];
        if (argType != DevConsoleArgType::String && argType != DevConsoleArgType::Name && argType != DevConsoleArgType::None)
        {
            hint += ':';
            hint += DevConsoleCommandInfo::ArgTypeToString(argType);
        }
    }

    if (!hint.empty())
    {
        Vec2 hintMins = box.mins;
        hintMins.x += font.GetOffsetXOfCharIndex(prefixedLine, (int) prefixedLine.size(), cellHeight);
        font.AddVertsForText2D(vbo, hintMins, cellHeight, hint, hintTint);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::Startup()
{
    m_vbo = g_renderer->MakeVertexBuffer<Vertex_PCU>();
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::Shutdown()
{
    g_renderer->ReleaseVertexBuffer(m_vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::SetOutputLog(DevConsoleLog* log)
{
    m_outputLog = log;
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::Update(float deltaSeconds)
{
    m_caretAnimationFraction += deltaSeconds;
    while (m_caretAnimationFraction > 1.f)
    {
        m_caretAnimationFraction -= 1.f;
    }
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::InputChar(uint8_t character)
{
    if (IsSelecting())
    {
        DeleteSelection();
    }
    m_input.m_line.insert(m_input.m_line.begin() + m_caretIndex, (char) character);
    m_caretIndex++;
}



//----------------------------------------------------------------------------------------------------------------------
std::string DevConsoleInput::GetLine()
{
    return m_input.m_line;
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::SetLine(std::string const& line)
{
    m_caretIndex = 0;
    m_selectionStartIndex = -1;
    m_input.m_line = line;
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::Delete()
{
    if (IsSelecting())
    {
        DeleteSelection();
    }
    else if (!m_input.m_line.empty() && m_caretIndex != (int) m_input.m_line.size())
    {
        m_input.m_line.erase(m_input.m_line.begin() + m_caretIndex);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::DeleteAll()
{
    m_input.m_line.clear();
    m_caretIndex = 0;
	m_selectionStartIndex = -1;
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::Backspace()
{
    if (IsSelecting())
    {
        DeleteSelection();
    }
    else if (m_caretIndex > 0)
    {
        m_input.m_line.erase(m_input.m_line.begin() + m_caretIndex - 1);
        m_caretIndex--;
    }
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::Enter()
{
    if (m_input.m_line == "")
    {
        return;
    }
    
    m_outputLog->AddLine(m_input);
    
    NamedProperties args;
    args.Set("Command", m_input.m_line);
    m_commandEntered.Broadcast(args);

    m_input.m_line.clear();
    m_caretIndex = 0;
    m_selectionStartIndex = -1; // A stale selection on the now-empty line would erase out of range on the next keypress
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::MoveCaret(int offset, bool wantsToSelect)
{
    if (!wantsToSelect && !IsSelecting())
    {
        // Normal case, not selecting and we don't already have something selected
        m_caretIndex += offset;
        m_caretIndex = MathUtils::Clamp(m_caretIndex, 0, (int) m_input.m_line.size());
    }
    
    else if (!wantsToSelect && IsSelecting())
    {
        // We want to stop selecting, then move caret
        m_selectionStartIndex = -1;
        m_caretIndex += offset;
        m_caretIndex = MathUtils::Clamp(m_caretIndex, 0, (int) m_input.m_line.size());
    }
    
    else if (wantsToSelect && IsSelecting())
    {
        // Continue the selection normally
        m_caretIndex += offset;
        m_caretIndex = MathUtils::Clamp(m_caretIndex, 0, (int) m_input.m_line.size());
    }
    
    else if (wantsToSelect && !IsSelecting())
    {
        // We want to begin selecting
        int caretIndexBefore = m_caretIndex;
        m_caretIndex += offset;
        m_caretIndex = MathUtils::Clamp(m_caretIndex, 0, (int) m_input.m_line.size());
        if (caretIndexBefore != m_caretIndex)
        {
            // We successfully moved the caret, so select
            m_selectionStartIndex = caretIndexBefore;
        }
    }

    if (m_selectionStartIndex == m_caretIndex)
    {
        // Not really selecting anymore
        m_selectionStartIndex = -1;
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool DevConsoleInput::IsSelecting() const
{
    return m_selectionStartIndex != -1;
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::MoveCaretToEndOfLine()
{
    m_caretIndex = (int) m_input.m_line.size();
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::RenderToBox(AABB2 const& box) const
{
    RenderBackground(box);
    
    // Draw Input line selection and text
    float squeezeAmount = box.GetHeight() / 15.f;
    AABB2 textBox = box;
    textBox.Squeeze(squeezeAmount);
    
    RenderSelection(textBox);
    RenderText(textBox);
    RenderCaret(textBox);
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::RenderBackground(AABB2 const& box) const
{
    VertexBuffer& vbo = *g_renderer->GetVertexBuffer(m_vbo);
    vbo.ClearVerts();
    VertexUtils::AddVertsForAABB2(vbo, box, Rgba8::DarkGray);

    g_renderer->BindShader();
    g_renderer->BindTexture();
    g_renderer->DrawVertexBuffer(vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::RenderText(AABB2 const& box) const
{
    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }

    VertexBuffer& vbo = *g_renderer->GetVertexBuffer(m_vbo);
    vbo.ClearVerts();

    float alpha = MathUtils::RangeMapClamped(m_caretAnimationFraction, 0.f, 1.f, 75.f, 100.f);
    Rgba8 hintTint = Rgba8(155, 155, 155, static_cast<uint8_t>(alpha));

    // Once the first word names a command with known args, hint the args instead of guessing the command name
    std::string trimmedLine = m_input.m_line;
    StringUtils::TrimLeadingWhitespace(trimmedLine);
    int numLeadingSpaces = (int) (m_input.m_line.size() - trimmedLine.size());
    Strings pieces = StringUtils::SplitStringOnDelimiter(trimmedLine, ' ');
    DevConsoleCommandInfo const* commandInfo = nullptr;
    if (!pieces.empty())
    {
        commandInfo = g_devConsole->FindDevConsoleCommandInfo(pieces[0]);
    }

    if (commandInfo && !commandInfo->m_argNames.empty())
    {
        AddVertsForCommandLine(vbo, *font, box, m_input.m_line, pieces, numLeadingSpaces, *commandInfo, hintTint);
    }
    else
    {
        // The guess ignores leading spaces, so draw it after them to line up with the typed command
        std::string guess = g_devConsole->GuessCommandInput(m_input.m_line);
        std::string leadingSpaces = m_input.m_line.substr(0, numLeadingSpaces);
        font->AddVertsForText2D(vbo, box.mins, box.GetHeight(), LINE_PREFIX + leadingSpaces + guess, hintTint);
        font->AddVertsForText2D(vbo, box.mins, box.GetHeight(), LINE_PREFIX + m_input.m_line, Rgba8::White);
    }

    font->SetRendererState(*g_renderer);
    g_renderer->DrawVertexBuffer(vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::RenderSelection(AABB2 const& box) const
{
    if (!IsSelecting())
    {
        return;
    }
    
    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }
    
    float caretThickness = 1.f / (float) g_window->GetWidth();
    
    float textHeight = box.GetHeight();
    float selectionStartOffsetX = font->GetOffsetXOfCharIndex(LINE_PREFIX + m_input.m_line, m_selectionStartIndex + (int) LINE_PREFIX.size(), textHeight);
    float caretOffsetX = font->GetOffsetXOfCharIndex(LINE_PREFIX + m_input.m_line, m_caretIndex + (int) LINE_PREFIX.size(), textHeight);

    // The selection can extend either side of the caret, so order the edges (an inverted box would render backwards)
    float leftOffsetX = MathUtils::Min(selectionStartOffsetX, caretOffsetX);
    float rightOffsetX = MathUtils::Max(selectionStartOffsetX, caretOffsetX);

    AABB2 selectionBox;
    selectionBox.mins = box.mins;
    selectionBox.mins.x += leftOffsetX - caretThickness;
    selectionBox.maxs = box.mins;
    selectionBox.maxs.y = box.maxs.y;
    selectionBox.maxs.x += rightOffsetX + caretThickness;

    VertexBuffer& vbo = *g_renderer->GetVertexBuffer(m_vbo);
    vbo.ClearVerts();
    
    VertexUtils::AddVertsForAABB2(vbo, selectionBox, Rgba8(0,171,240, 100));
    g_renderer->DrawVertexBuffer(vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::RenderCaret(AABB2 const& box) const
{
    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }

    Rgba8 caretTint = Rgba8(255, 255, 255, (uint8_t) (m_caretAnimationFraction * 255.f));
    float textHeight = box.GetHeight();
    float caretThickness = 1.f / (float) g_window->GetWidth();
    
    AABB2 caretBox;
    float caretOffsetX = font->GetOffsetXOfCharIndex(LINE_PREFIX + m_input.m_line, m_caretIndex + (int) LINE_PREFIX.size(), textHeight);
    caretBox.mins = box.mins;
    caretBox.mins.x += caretOffsetX - caretThickness;
    caretBox.maxs = box.mins;
    caretBox.maxs.y = box.maxs.y;
    caretBox.maxs.x += caretOffsetX + caretThickness;

    VertexBuffer& vbo = *g_renderer->GetVertexBuffer(m_vbo);
    vbo.ClearVerts();
    
    VertexUtils::AddVertsForAABB2(vbo, caretBox, caretTint);
    g_renderer->BindShader();
    g_renderer->BindTexture();
    g_renderer->DrawVertexBuffer(vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::RenderInputGuessesToBox(AABB2 const& box, int maxLines /*= 10*/) const
{
    std::vector<std::string> guesses = g_devConsole->GetTopInputGuesses(m_input.m_line, 10);

    int numLines = MathUtils::Min((int) guesses.size(), maxLines);

    if (guesses.empty())
    {
        return;
    }

	AABB2 truncatedBox = box;
    float lineHeight = box.GetHeight() / (float) maxLines;
    truncatedBox.maxs.y = truncatedBox.mins.y + lineHeight * (float) numLines;
	RenderBackground(truncatedBox);

    Font const* font = g_renderer->GetDefaultFont();
    if (!font)
    {
        return;
    }

    VertexBuffer& vbo = *g_renderer->GetVertexBuffer(m_vbo);
    vbo.ClearVerts();

    for (int i = 0; i < (int) guesses.size() && i < numLines; ++i)
    {
        std::string guess = guesses[i];
        AABB2 lineBox = box;
        lineBox.mins.y += i * lineHeight;
        lineBox.maxs.y = lineBox.mins.y + lineHeight;
        font->AddVertsForText2D(vbo, lineBox.mins, lineBox.GetHeight(), guess, Rgba8::White);
	}

    font->SetRendererState(*g_renderer);

    g_renderer->DrawVertexBuffer(vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::CopyToClipboard() const
{

}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::PasteFromClipboard()
{
    std::string clipboardText;
    #if defined(_WIN32)
        if (!::OpenClipboard(nullptr))
        {
            return;
        }

        HANDLE clipboardHandle = ::GetClipboardData(CF_TEXT);
        if (clipboardHandle == nullptr)
        {
            ::CloseClipboard();
            return;
        }

        char* clipboardData = static_cast<char*>(::GlobalLock(clipboardHandle));
        if (clipboardData == nullptr)
        {
            ::CloseClipboard();
            return;
        }

        clipboardText = std::string(clipboardData);
        ::GlobalUnlock(clipboardHandle);
        ::CloseClipboard();

		// Keep only characters you could type (same range as DevConsole::HandleChar), so newlines/tabs don't end up in the command
		std::string printableText;
		for (char c : clipboardText)
		{
			if (c >= 32 && c <= 126)
			{
				printableText += c;
			}
		}

		// Pasting replaces the selection, like typing does
		if (IsSelecting())
		{
			DeleteSelection();
		}

		// Insert clipboard text at the current caret position, and put the caret after it
		m_input.m_line.insert(m_input.m_line.begin() + m_caretIndex, printableText.begin(), printableText.end());
		m_caretIndex += (int) printableText.size();
    #endif // _WIN32
}



//----------------------------------------------------------------------------------------------------------------------
void DevConsoleInput::DeleteSelection()
{
    int lowerIndex = MathUtils::Min(m_selectionStartIndex, m_caretIndex);
    int upperIndex = MathUtils::Max(m_selectionStartIndex, m_caretIndex);
    m_input.m_line.erase(m_input.m_line.begin() + lowerIndex, m_input.m_line.begin() + upperIndex);
    m_selectionStartIndex = -1;
    m_caretIndex = lowerIndex;
}