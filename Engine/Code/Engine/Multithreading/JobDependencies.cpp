// Bradley Christensen - 2022-2026
#include "JobDependencies.h"



//----------------------------------------------------------------------------------------------------------------------
DependencyMask::DependencyMask(BitMask components, SingletonBitMask singletons) : m_components(components), m_singletons(singletons)
{
}



//----------------------------------------------------------------------------------------------------------------------
DependencyMask DependencyMask::GetAll()
{
    return DependencyMask(~static_cast<BitMask>(0), ~static_cast<SingletonBitMask>(0));
}



//----------------------------------------------------------------------------------------------------------------------
bool DependencyMask::IsEmpty() const
{
    return m_components == 0 && m_singletons == 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool DependencyMask::Overlaps(DependencyMask const& other) const
{
    return (m_components & other.m_components) != 0 || (m_singletons & other.m_singletons) != 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool DependencyMask::Contains(DependencyMask const& other) const
{
    bool const hasComponents = (m_components & other.m_components) == other.m_components;
    bool const hasSingletons = (m_singletons & other.m_singletons) == other.m_singletons;
    return hasComponents && hasSingletons;
}



//----------------------------------------------------------------------------------------------------------------------
DependencyMask DependencyMask::operator|(DependencyMask const& other) const
{
    return DependencyMask(m_components | other.m_components, m_singletons | other.m_singletons);
}



//----------------------------------------------------------------------------------------------------------------------
DependencyMask& DependencyMask::operator|=(DependencyMask const& other)
{
    m_components |= other.m_components;
    m_singletons |= other.m_singletons;
    return *this;
}



//----------------------------------------------------------------------------------------------------------------------
JobDependencies::JobDependencies(DependencyMask const& readDeps, DependencyMask const& writeDeps) : m_readDependencies(readDeps), m_writeDependencies(writeDeps)
{
}



//----------------------------------------------------------------------------------------------------------------------
bool JobDependencies::SharesDependencies(JobDependencies const& other) const
{
    if (m_writeDependencies.Overlaps(other.m_writeDependencies))
    {
        return true;
    }

    if (m_writeDependencies.Overlaps(other.m_readDependencies))
    {
        return true;
    }

    if (m_readDependencies.Overlaps(other.m_writeDependencies))
    {
        return true;
    }

    return false;
}
