// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Math/AABB2.h"
#include "Engine/Renderer/RendererUtils.h"
#include "Engine/Renderer/Rgba8.h"
#include <cstdint>
#include <string>
#include <vector>



class Font;
class GridSpriteSheet;
class Renderer;
class VertexBuffer;
struct Vec2;



//----------------------------------------------------------------------------------------------------------------------
enum class UIDrawCommandType : uint8_t
{
	Quad,
	Border,
	Text,
	Sprite,
};



//----------------------------------------------------------------------------------------------------------------------
struct UIDrawCommand
{
	UIDrawCommandType m_type = UIDrawCommandType::Quad;
	AABB2 m_bounds; // Text only uses the mins
	Rgba8 m_tint;
	float m_size = 0.f; // Border thickness or text size
	std::string m_text; // One line
	GridSpriteSheet const* m_spriteSheet = nullptr; // Only for sprites. Has to stay loaded until it's drawn
	int m_spriteIndex = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// UI Draw List
//
// Everything a UIContext will draw this frame, in order. Adding to it doesn't touch the renderer, so the UI can be built
// at any point in the frame, and drawn later.
//
class UIDrawList
{
public:

	void Clear();
	void AddQuad(AABB2 const& bounds, Rgba8 const& tint);
	void AddBorder(AABB2 const& bounds, float thickness, Rgba8 const& tint);
	void AddTextLine(Vec2 const& mins, float textSize, std::string const& text, Rgba8 const& tint);
	void AddSprite(AABB2 const& bounds, GridSpriteSheet const& spriteSheet, int spriteIndex, Rgba8 const& tint);

	void Render(Renderer& renderer, Font const* font) const; // Begin a camera first
	void ReleaseResources(Renderer& renderer);

	std::vector<UIDrawCommand> const& GetCommands() const;

private:

	VertexBuffer& GetClearedVertexBuffer(Renderer& renderer, int bufferIndex) const;

private:

	std::vector<UIDrawCommand> m_commands;
	mutable std::vector<VertexBufferID> m_vertexBuffers; // Made as they're needed, then reused every frame
};
