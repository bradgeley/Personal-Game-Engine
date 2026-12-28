// Bradley Christensen - 2022-2026
#include "System.h"
#include "AdminSystem.h"



//----------------------------------------------------------------------------------------------------------------------
System::System(Name name, Rgba8 const& debugTint) : m_name(name), m_debugTint(debugTint)
{

}



//----------------------------------------------------------------------------------------------------------------------
void System::ToggleIsActive()
{
	m_isActive = !m_isActive;
}



//----------------------------------------------------------------------------------------------------------------------
Rgba8 const& System::GetDebugTint() const
{
	return m_debugTint;
}



//----------------------------------------------------------------------------------------------------------------------
DependencyMask const& System::GetReadDependencies() const
{
	return m_readDependencies;
}



//----------------------------------------------------------------------------------------------------------------------
DependencyMask const& System::GetWriteDependencies() const
{
	return m_writeDependencies;
}



//----------------------------------------------------------------------------------------------------------------------
void System::AddWriteAllDependencies()
{
	m_writeDependencies = DependencyMask::GetAll();
}



//----------------------------------------------------------------------------------------------------------------------
DependencyMask System::GetDependencyMaskInternal(std::type_index type) const
{
	return g_ecs->GetDependencyMask(type);
}