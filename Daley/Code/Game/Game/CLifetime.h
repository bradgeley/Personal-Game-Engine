// Bradley Christensen - 2022-2026
#pragma once

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
struct CLifetime
{
public:

    CLifetime() = default;
	explicit CLifetime(void const* xmlElement);

	void SetLifetime(float lifetime);

    void Serialize(BinaryArchive& archive);

public:

	float m_lifetime            = -1.f;         // < 0 means infinite
	float m_lifetimeRemaining   = -1.f;         // < 0 means infinite
};
