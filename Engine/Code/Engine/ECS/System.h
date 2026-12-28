// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Renderer/Rgba8.h"
#include "Engine/Core/Name.h"
#include "Engine/Multithreading/JobDependencies.h"
#include "Config.h"
#include <typeindex>



class AdminSystem;
struct SystemContext;



//----------------------------------------------------------------------------------------------------------------------
// System
//
// One pass of logic over the game
//
class System
{
	friend class AdminSystem;

public:

	explicit System(Name name = "Unnamed System", Rgba8 const& debugTint = Rgba8::Magenta);
	virtual ~System() = default;

	virtual void Startup()											{}  // Main thread, once per system
	virtual void Shutdown() const									{}  // Main thread, once per system

	virtual void BeginFrame(SystemContext const&) const				{}  // Main thread, once per system, before any systems run
	virtual void PreRun(SystemContext const&) const					{}	// Workers or main, once per system
	virtual void Run(SystemContext const&) const					{}  // Workers or main, may be more than 1 thread when splitting
	virtual void PostRun(SystemContext const&) const				{}  // Workers or main, once per system
	virtual void EndFrame(SystemContext const&) const				{}  // Main thread, once per system, after all systems run

	bool IsActive() const											{ return m_isActive; }
	void SetActive(bool isActive)									{ m_isActive = isActive; }
	bool ShouldRun(float deltaSeconds) const						{ return m_isActive && !m_ignoreRun && (m_runWhilePaused || deltaSeconds > 0.f); }
	void ToggleIsActive();
	void SetLocalPriority(int localPriority)						{ m_localPriority = localPriority; }
	void SetGlobalPriority(int globalPriority)						{ m_globalPriority = globalPriority; }
	int	 GetLocalPriority() const									{ return m_localPriority; }
	int	 GetGlobalPriority() const									{ return m_globalPriority; }
	int	 GetSystemSplittingNumJobs() const							{ return m_systemSplittingNumJobs; }
	void SetSystemSplittingNumJobs(int numThreads)					{ m_systemSplittingNumJobs = numThreads; }
	bool GetRunOnMainThread() const									{ return m_runOnMainThread; }
	Name GetName() const											{ return m_name; }
	Rgba8 const& GetDebugTint() const;

	DependencyMask const& GetReadDependencies() const;
	DependencyMask const& GetWriteDependencies() const;

protected:

	template<typename...CTypes>
	void AddWriteDependencies();

	template<typename...CTypes>
	void AddReadDependencies();

	void AddWriteAllDependencies();

private:

	DependencyMask GetDependencyMaskInternal(std::type_index type) const;

protected:

	Name				m_name						= "Unnamed System";
	Rgba8				m_debugTint					= Rgba8::Magenta;
	bool				m_isActive					= true;
	bool				m_ignoreRun					= false;
	bool				m_runWhilePaused			= true;
	int					m_systemSplittingNumJobs	= 1; // 0-1 means do not split the system
	bool				m_runOnMainThread			= false; // PreRun, Run and PostRun on the main thread, for systems that draw (WebGL only works there). Split Run chunks still go to workers, so only split one whose Run doesn't draw.

	int					m_localPriority				= -1;
	int					m_globalPriority			= -1;
	DependencyMask		m_readDependencies;
	DependencyMask		m_writeDependencies;
};



//----------------------------------------------------------------------------------------------------------------------
template<typename...CTypes>
void System::AddWriteDependencies()
{
	(m_writeDependencies |= ... |= GetDependencyMaskInternal(std::type_index(typeid(CTypes))));
}



//----------------------------------------------------------------------------------------------------------------------
template<typename...CTypes>
void System::AddReadDependencies()
{
	(m_readDependencies |= ... |= GetDependencyMaskInternal(std::type_index(typeid(CTypes))));
}
