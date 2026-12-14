// Bradley Christensen - 2022-2026
#include "UIDrawList.h"
#include "Engine/Assets/Font.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"



//----------------------------------------------------------------------------------------------------------------------
static void AddVertsForCommand(VertexBuffer& out_verts, UIDrawCommand const& command, Font const* font)
{
	switch (command.m_type)
	{
		case UIDrawCommandType::Quad:
		{
			VertexUtils::AddVertsForAABB2(out_verts, command.m_bounds, command.m_tint);
			break;
		}
		case UIDrawCommandType::Border:
		{
			VertexUtils::AddVertsForWireBox2D(out_verts, command.m_bounds, command.m_size, command.m_tint);
			break;
		}
		case UIDrawCommandType::Text:
		{
			if (font)
			{
				font->AddVertsForText2D(out_verts, command.m_bounds.mins, command.m_size, command.m_text, command.m_tint);
			}
			break;
		}
		case UIDrawCommandType::Sprite:
		{
			VertexUtils::AddVertsForAABB2(out_verts, command.m_bounds, command.m_tint, command.m_spriteSheet->GetSpriteUVs(command.m_spriteIndex));
			break;
		}
		default:
		{
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
static bool HaveSameTexture(UIDrawCommand const& a, UIDrawCommand const& b)
{
	bool const isSameKind = (a.m_type == UIDrawCommandType::Text) == (b.m_type == UIDrawCommandType::Text);
	return isSameKind && a.m_spriteSheet == b.m_spriteSheet;
}



//----------------------------------------------------------------------------------------------------------------------
void UIDrawList::Clear()
{
	m_commands.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void UIDrawList::AddQuad(AABB2 const& bounds, Rgba8 const& tint)
{
	UIDrawCommand& command = m_commands.emplace_back();
	command.m_type = UIDrawCommandType::Quad;
	command.m_bounds = bounds;
	command.m_tint = tint;
}



//----------------------------------------------------------------------------------------------------------------------
void UIDrawList::AddBorder(AABB2 const& bounds, float thickness, Rgba8 const& tint)
{
	UIDrawCommand& command = m_commands.emplace_back();
	command.m_type = UIDrawCommandType::Border;
	command.m_bounds = bounds;
	command.m_tint = tint;
	command.m_size = thickness;
}



//----------------------------------------------------------------------------------------------------------------------
void UIDrawList::AddTextLine(Vec2 const& mins, float textSize, std::string const& text, Rgba8 const& tint)
{
	UIDrawCommand& command = m_commands.emplace_back();
	command.m_type = UIDrawCommandType::Text;
	command.m_bounds = AABB2(mins, mins);
	command.m_tint = tint;
	command.m_size = textSize;
	command.m_text = text;
}



//----------------------------------------------------------------------------------------------------------------------
void UIDrawList::AddSprite(AABB2 const& bounds, GridSpriteSheet const& spriteSheet, int spriteIndex, Rgba8 const& tint)
{
	UIDrawCommand& command = m_commands.emplace_back();
	command.m_type = UIDrawCommandType::Sprite;
	command.m_bounds = bounds;
	command.m_tint = tint;
	command.m_spriteSheet = &spriteSheet;
	command.m_spriteIndex = spriteIndex;
}



//----------------------------------------------------------------------------------------------------------------------
// Draws each run of neighboring commands that use the same texture together. Never reorders them, so whatever was added
// later ends up on top.
//
void UIDrawList::Render(Renderer& renderer, Font const* font) const
{
	int bufferIndex = 0;
	size_t commandIndex = 0;
	while (commandIndex < m_commands.size())
	{
		UIDrawCommand const& firstCommand = m_commands[commandIndex];

		VertexBuffer& verts = GetClearedVertexBuffer(renderer, bufferIndex);
		++bufferIndex;

		while (commandIndex < m_commands.size() && HaveSameTexture(m_commands[commandIndex], firstCommand))
		{
			AddVertsForCommand(verts, m_commands[commandIndex], font);
			++commandIndex;
		}

		if (firstCommand.m_type == UIDrawCommandType::Text && font)
		{
			font->SetRendererState(renderer);
		}
		else if (firstCommand.m_spriteSheet)
		{
			renderer.BindShader();
			firstCommand.m_spriteSheet->SetRendererState();
		}
		else
		{
			renderer.BindTexture();
			renderer.BindShader();
		}
		renderer.DrawVertexBuffer(verts);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void UIDrawList::ReleaseResources(Renderer& renderer)
{
	for (VertexBufferID const& id : m_vertexBuffers)
	{
		renderer.ReleaseVertexBuffer(id);
	}
	m_vertexBuffers.clear();
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<UIDrawCommand> const& UIDrawList::GetCommands() const
{
	return m_commands;
}



//----------------------------------------------------------------------------------------------------------------------
VertexBuffer& UIDrawList::GetClearedVertexBuffer(Renderer& renderer, int bufferIndex) const
{
	if (bufferIndex >= static_cast<int>(m_vertexBuffers.size()))
	{
		m_vertexBuffers.push_back(renderer.MakeVertexBuffer<Vertex_PCU>());
	}

	VertexBuffer& verts = *renderer.GetVertexBuffer(m_vertexBuffers[bufferIndex]);
	verts.ClearVerts();
	return verts;
}
