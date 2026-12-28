// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// What a job reads or writes, one bit for each thing. The ECS gives components and singletons their own 64 bits each
//
struct DependencyMask
{
public:

    DependencyMask() = default;
    DependencyMask(uint64_t components, uint64_t singletons = 0);

    static DependencyMask GetAll();

    bool IsEmpty() const;
    bool Overlaps(DependencyMask const& other) const;
    bool Contains(DependencyMask const& other) const; // All of it
    DependencyMask operator|(DependencyMask const& other) const;
    DependencyMask& operator|=(DependencyMask const& other);

public:

    uint64_t m_components   = 0;
    uint64_t m_singletons   = 0;
};



//----------------------------------------------------------------------------------------------------------------------
struct JobDependencies
{
public:

    JobDependencies() = default;
    JobDependencies(DependencyMask const& readDeps, DependencyMask const& writeDeps);
    bool SharesDependencies(JobDependencies const& other) const;

public:

    DependencyMask m_readDependencies;
    DependencyMask m_writeDependencies;
};
