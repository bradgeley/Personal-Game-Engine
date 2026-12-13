// Bradley Christensen - 2022-2026
#include "RandomNumberGenerator.h"
#include "Engine/Core/BinaryArchive.h"
#include <cstdlib>
#include <random>
#include <sstream>



RandomNumberGenerator* g_rng = nullptr;



//----------------------------------------------------------------------------------------------------------------------
RandomNumberGenerator::RandomNumberGenerator(size_t seed) : m_seed(seed)
{
    #if INTPTR_MAX == INT64_MAX
        m_mersenneTwister = std::mt19937_64();
    #else
        m_mersenneTwister = std::mt19937();
    #endif

    SetSeed(seed);
}



//----------------------------------------------------------------------------------------------------------------------
void RandomNumberGenerator::SetSeed(size_t seed)
{
    std::unique_lock lock(m_randMutex);
    m_seed = seed;
    m_mersenneTwister.seed(m_seed);
}



//----------------------------------------------------------------------------------------------------------------------
size_t RandomNumberGenerator::GenerateRandomSeed()
{
    std::unique_lock lock(m_randMutex); // Makes rand() thread safe
    #if INTPTR_MAX == INT64_MAX
        m_seed = (static_cast<size_t>(m_randomDevice()) << 32) | static_cast<size_t>(m_randomDevice());
    #else
        m_seed = static_cast<size_t>(m_randomDevice());
    #endif
    m_mersenneTwister.seed(m_seed);
    return m_seed;
}



//----------------------------------------------------------------------------------------------------------------------
unsigned int RandomNumberGenerator::Rand()
{
    std::unique_lock lock(m_randMutex);
    return m_randomDevice();
}



//----------------------------------------------------------------------------------------------------------------------
int RandomNumberGenerator::PlusOrMinus(float oddsPlus)
{
    return CoinFlip(oddsPlus) ? 1 : -1;
}



//----------------------------------------------------------------------------------------------------------------------
int RandomNumberGenerator::GetRandomIntInRange(int minInclusive, int maxInclusive)
{
    std::uniform_int_distribution<int> dist(minInclusive, maxInclusive);

    std::unique_lock lock(m_randMutex);
    return dist(m_mersenneTwister);
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 RandomNumberGenerator::GetRandomVecInRange2D(Vec2 minInclusive, Vec2 maxInclusive)
{
    std::uniform_real_distribution<float> xdist(minInclusive.x, maxInclusive.x);
    std::uniform_real_distribution<float> ydist(minInclusive.y, maxInclusive.y);

    std::unique_lock lock(m_randMutex);
    float randomX = xdist(m_mersenneTwister);
    float randomY = ydist(m_mersenneTwister);
    return Vec2(randomX, randomY);
}



//----------------------------------------------------------------------------------------------------------------------
float RandomNumberGenerator::GetRandomFloatZeroToOne()
{
    std::uniform_real_distribution<float> xdist(0.f, 1.f);

    std::unique_lock lock(m_randMutex);
    return xdist(m_mersenneTwister);
}



//----------------------------------------------------------------------------------------------------------------------
float RandomNumberGenerator::GetRandomFloatInRange(float minInclusive, float maxInclusive)
{
    std::uniform_real_distribution<float> xdist(minInclusive, maxInclusive);

    std::unique_lock lock(m_randMutex);
    return xdist(m_mersenneTwister);
}



//----------------------------------------------------------------------------------------------------------------------
bool RandomNumberGenerator::CoinFlip(float oddsTrue)
{
    // Strictly less than: the roll is in [0, 1), so <= let CoinFlip(0.f) come up true when the roll was exactly 0
    return GetRandomFloatZeroToOne() < oddsTrue;
}



//----------------------------------------------------------------------------------------------------------------------
int RandomNumberGenerator::GetRandomInt()
{
    std::uniform_int_distribution<int> dist(std::numeric_limits<int>::min(), std::numeric_limits<int>::max());

    std::unique_lock lock(m_randMutex);
    return dist(m_mersenneTwister);
}



//----------------------------------------------------------------------------------------------------------------------
size_t RandomNumberGenerator::GetRandomSizeT()
{
    std::uniform_int_distribution<size_t> dist(0, std::numeric_limits<size_t>::max());

    std::unique_lock lock(m_randMutex);
    return dist(m_mersenneTwister);
}



//----------------------------------------------------------------------------------------------------------------------
void RandomNumberGenerator::Serialize(BinaryArchive& archive)
{
    std::unique_lock lock(m_randMutex);

    // The stream operators are the only way to get at the state
    std::string state;
    if (archive.IsWriting())
    {
        std::ostringstream stateStream;
        stateStream << m_mersenneTwister;
        state = stateStream.str();
    }

    uint64_t seed = static_cast<uint64_t>(m_seed);
    archive.Serialize(seed, state);
    if (archive.IsWriting() || archive.HasError())
    {
        return;
    }

    // Check it's a full list of numbers first. MSVC throws if it isn't, and exceptions are disabled.
    std::istringstream checkStream(state);
    size_t numValues = 0;
    uint64_t value = 0;
    while (checkStream >> value)
    {
        ++numValues;
    }
    if (!checkStream.eof() || numValues < m_mersenneTwister.state_size)
    {
        archive.SetError("Random number generator state is invalid");
        return;
    }

    std::istringstream stateStream(state);
    stateStream >> m_mersenneTwister;
    m_seed = static_cast<size_t>(seed);
}
