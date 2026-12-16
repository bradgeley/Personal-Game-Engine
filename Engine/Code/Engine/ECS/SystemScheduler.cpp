// Bradley Christensen - 2022-2026
#include "SystemScheduler.h"
#include "Game/Framework/EngineBuildPreferences.h"
#include "AdminSystem.h"
#include "Config.h"
#include "System.h"
#include "SystemContext.h"
#include "SystemSubgraph.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Multithreading/JobGraph.h"
#include "Engine/Multithreading/JobSystem.h"
#include "Engine/Performance/PerformanceDebugWindow.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Time/Time.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
static Name s_ecsSectionName = "ECS";



//----------------------------------------------------------------------------------------------------------------------
void RunSystem(SystemContext& context);
void SplitSystem(SystemContext const& context, int numJobs);



//----------------------------------------------------------------------------------------------------------------------
// Calls PreRun, Run (or splits system into multiple RunSystemJob), and PostRun on a system
//
struct AutoMultithreadedRunSystemJob : public Job
{
public:

	explicit AutoMultithreadedRunSystemJob(SystemContext const& context) : m_context(context)
	{
		m_priority = context.m_system->GetLocalPriority();
		m_jobDependencies.m_readDependencies = context.m_system->GetReadDependencies();
		m_jobDependencies.m_writeDependencies = context.m_system->GetWriteDependencies();
		m_runOnMainThread = context.m_system->GetRunOnMainThread();
	}

	virtual void Execute() override
	{
		RunSystem(m_context);
	}

protected:

	SystemContext m_context;
};



//----------------------------------------------------------------------------------------------------------------------
// Calls Run on a system
//
struct SplitSystemJob : public Job
{
public:

	explicit SplitSystemJob(SystemContext const& context) : m_context(context)
	{
		m_priority = context.m_system->GetLocalPriority();
		m_jobDependencies.m_readDependencies = context.m_system->GetReadDependencies();
		m_jobDependencies.m_writeDependencies = context.m_system->GetWriteDependencies();
	}

	virtual void Execute() override
	{
		m_context.m_system->Run(m_context);
	}

protected:

	SystemContext m_context;
};



//----------------------------------------------------------------------------------------------------------------------
SystemScheduler::SystemScheduler(AdminSystem* admin) : g_ecs(admin)
{

}



//----------------------------------------------------------------------------------------------------------------------
static bool SystemPriorityComparator(System* a, System* b) 
{
	return (a->GetLocalPriority()) < (b->GetLocalPriority());
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::ScheduleFrame(std::vector<SystemSubgraph>& systems)
{
	Cleanup();

	for (SystemSubgraph& subgraph : systems)
	{
		m_systemSubgraphs.push_back(&subgraph);
	}
	
	// Within each subgraph, sort each system by priority
	for (SystemSubgraph* subgraph : m_systemSubgraphs)
	{
		// stable_sort: systems with equal priority keep their registration order instead of possibly swapping between frames
		std::stable_sort(subgraph->m_systems.begin(), subgraph->m_systems.end(), SystemPriorityComparator);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::RunFrame(float deltaSeconds)
{
	// Begin Frame
	for (auto& systemSubgraph : m_systemSubgraphs)
	{
		for (auto& system : systemSubgraph->m_systems)
		{
			SystemContext context(system, deltaSeconds);
			system->BeginFrame(context);
		}
	}

	if (g_jobSystem && g_ecs->IsAutoMultithreadingActive())
	{
		RunFrame_AutoMultithreaded(deltaSeconds);
	}
	else
	{
		RunFrame_Singlethreaded(deltaSeconds);
	}

	// End Frame
	for (auto& systemSubgraph : m_systemSubgraphs)
	{
		for (auto& system : systemSubgraph->m_systems)
		{
			SystemContext context(system, deltaSeconds);
			system->EndFrame(context);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::RunSubgraph(SystemSubgraph const& subgraph, float deltaSeconds) const
{
	SystemSubgraph copy = subgraph;
	std::stable_sort(copy.m_systems.begin(), copy.m_systems.end(), SystemPriorityComparator);
	
	bool multithreaded = g_jobSystem && g_ecs->IsAutoMultithreadingActive();
	TryRunSubgraph(copy, deltaSeconds, multithreaded);
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::SplitEntities(SystemContext& context, int jobID, int numJobs)
{
	context.m_didSystemSplit = true;
	context.m_systemSplittingJobID = jobID;
	context.m_systemSplittingNumJobs = numJobs;

	MathUtils::SplitIndices((int) MAX_ENTITIES, numJobs, jobID, context.m_startEntityID, context.m_endEntityID);
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::RunFrame_AutoMultithreaded(float deltaSeconds)
{
	for (SystemSubgraph* subgraph : m_systemSubgraphs)
	{
		TryRunSubgraph(*subgraph, deltaSeconds, true);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::RunFrame_Singlethreaded(float deltaSeconds)
{
	for (SystemSubgraph* subgraph : m_systemSubgraphs)
	{
		TryRunSubgraph(*subgraph, deltaSeconds, false);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::TryRunSubgraph(SystemSubgraph& subgraph, float deltaSeconds, bool multithreaded) const
{
	if (subgraph.m_timeStep >= SYSTEM_MIN_TIME_STEP)
	{
		subgraph.m_accumulatedTime += deltaSeconds;
		while (subgraph.m_accumulatedTime > subgraph.m_timeStep)
		{
			subgraph.m_accumulatedTime -= subgraph.m_timeStep;

			if (multithreaded)
			{
				RunSubgraph_AutoMultithreaded(subgraph, subgraph.m_timeStep);
			}
			else RunSubgraph_Singlethreaded(subgraph, subgraph.m_timeStep);
		}
	}
	else
	{
		// Just call using deltaSeconds
		if (multithreaded)
		{
			RunSubgraph_AutoMultithreaded(subgraph, deltaSeconds);
		}
		else RunSubgraph_Singlethreaded(subgraph, deltaSeconds);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void RunSystem(SystemContext& context)
{
	PerfItemData perfItem;
	perfItem.m_tint = context.m_system->GetDebugTint();
	perfItem.m_startTime = Time::GetCurrentTimeSeconds();

	// Tags this system's draws for the perf window. Per thread: other systems run in parallel.
	#if defined(PERF_WINDOW_TIME_GPU_DRAWS)
		Renderer::SetGpuDrawLabel(context.m_system->GetName());
	#endif

	int systemSplittingNumJobs = context.m_system->GetSystemSplittingNumJobs();
	if (g_jobSystem && g_ecs->IsSystemSplittingActive() && systemSplittingNumJobs > 1) // Splitting posts jobs, so it needs a job system
	{
		SplitSystem(context, systemSplittingNumJobs);
	}
	else
	{
		context.m_isPreOrPostRun = true;
		context.m_system->PreRun(context);

		context.m_isPreOrPostRun = false;
		context.m_system->Run(context);

		context.m_isPreOrPostRun = true;
		context.m_system->PostRun(context);
	}

	perfItem.m_endTime = Time::GetCurrentTimeSeconds();

	#if defined(PERF_WINDOW_TIME_GPU_DRAWS)
		Renderer::SetGpuDrawLabel(Name::Invalid);
	#endif

	if (g_performanceDebugWindow)
	{
		g_performanceDebugWindow->LogItem(perfItem, s_ecsSectionName, context.m_system->GetName());
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SplitSystem(SystemContext const& context, int numJobs)
{
	// Split system into multiple run jobs (this can be significantly slower than single threaded if the entity count is low
	//
	// The jobs and receipts are reused per thread instead of allocated for every split (this runs for every split system,
	// every frame). That's safe because the job system doesn't own these jobs (SetDeleteAfterCompletion(false)), and
	// CompleteJobs below only helps with these jobs, so they've all run and left the job system before this returns.
	// A split job only calls the system's Run, so SplitSystem never re-enters on the same thread.
	thread_local std::vector<SplitSystemJob> s_splitJobs;
	thread_local std::vector<JobID> s_jobReceipts;

	s_splitJobs.clear();
	s_splitJobs.reserve(numJobs); // Reserve up front: the job system holds pointers to these, so they can't move once posted
	s_jobReceipts.clear();
	s_jobReceipts.reserve(numJobs);

	SystemContext splitContext = context;
	splitContext.m_didSystemSplit = true;
	splitContext.m_systemSplittingNumJobs = numJobs;

	splitContext.m_isPreOrPostRun = true;
	splitContext.m_system->PreRun(splitContext);

	splitContext.m_isPreOrPostRun = false;
	for (int systemSplittingJobID = 0; systemSplittingJobID < numJobs; ++systemSplittingJobID)
	{
		// Copy the context, but split the entities amongst them
		SystemScheduler::SplitEntities(splitContext, systemSplittingJobID, numJobs);
		
		SplitSystemJob& job = s_splitJobs.emplace_back(splitContext);
		job.SetDeleteAfterCompletion(false);
		s_jobReceipts.push_back(g_jobSystem->PostJob(&job));
	}

	// Block until all the split jobs are complete
	g_jobSystem->CompleteJobs(s_jobReceipts);


	splitContext.m_isPreOrPostRun = true;
	splitContext.m_system->PostRun(splitContext);
}



//----------------------------------------------------------------------------------------------------------------------
// No job graph, just run each system (allowing splitting) one by one
//
void SystemScheduler::RunSubgraph_Singlethreaded(SystemSubgraph const& subgraph, float deltaSeconds) const
{
	for (System* const& system : subgraph.m_systems)
	{
		if (!system->ShouldRun(deltaSeconds))
		{
			continue;
		}

		SystemContext context(system, deltaSeconds);
		RunSystem(context);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Uses a job graph to run a single system subgraph
// - so system calls within that subgraph can happen simultaneously
//
void SystemScheduler::RunSubgraph_AutoMultithreaded(SystemSubgraph const& subgraph, float deltaSeconds) const
{
	JobGraph jobGraph;
	jobGraph.Reserve(subgraph.m_systems.size());
	
	for (System* const& system : subgraph.m_systems)
	{
		if (!system->ShouldRun(deltaSeconds))
		{
			continue;
		}

		SystemContext context(system, deltaSeconds);
		Job* job = new AutoMultithreadedRunSystemJob(context);
		jobGraph.AddJob(job);
	}
	g_jobSystem->ExecuteJobGraph(jobGraph);

	jobGraph.Cleanup();
}



//----------------------------------------------------------------------------------------------------------------------
void SystemScheduler::Cleanup()
{
	m_systemSubgraphs.clear();
}