// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
enum class AIMovementFlags : uint8_t
{
    IsWiggly = 1 << 0,
};



//----------------------------------------------------------------------------------------------------------------------
struct CAIController
{
public:

    CAIController() = default;
    explicit CAIController(void const* xmlElement);

    bool GetIsMovementWiggly() const;
    void SetIsMovementWiggly(bool isWiggly);

    void Serialize(BinaryArchive& archive);

public:

	uint8_t m_aiMovementFlags = 0;
};