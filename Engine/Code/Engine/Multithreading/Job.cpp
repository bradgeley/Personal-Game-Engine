// Bradley Christensen - 2022-2026
#include "Job.h"



//----------------------------------------------------------------------------------------------------------------------
int Job::GetJobPriority() const
{
    return m_priority;
}



//----------------------------------------------------------------------------------------------------------------------
bool Job::GetNeedsComplete() const
{
    return m_needsComplete;
}



//----------------------------------------------------------------------------------------------------------------------
bool Job::GetDeleteAfterCompletion() const
{
    return m_deleteAfterCompletion;
}



//----------------------------------------------------------------------------------------------------------------------
bool Job::GetRunOnMainThread() const
{
    return m_runOnMainThread;
}



//----------------------------------------------------------------------------------------------------------------------
JobDependencies const& Job::GetJobDependencies() const
{
    return m_jobDependencies;
}



//----------------------------------------------------------------------------------------------------------------------
void Job::SetNeedsComplete(bool needsComplete)
{
    m_needsComplete = needsComplete;
}



//----------------------------------------------------------------------------------------------------------------------
void Job::SetDeleteAfterCompletion(bool deleteAfterCompletion)
{
    m_deleteAfterCompletion = deleteAfterCompletion;
}



//----------------------------------------------------------------------------------------------------------------------
void Job::SetRunOnMainThread(bool runOnMainThread)
{
    m_runOnMainThread = runOnMainThread;
}



//----------------------------------------------------------------------------------------------------------------------
void Job::SetPriority(int priority)
{
	m_priority = priority;  
}



//----------------------------------------------------------------------------------------------------------------------
bool Job::IsValid() const
{
    return m_id != JobID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
bool Job::HasDependencies() const
{
    JobDependencies deps = GetJobDependencies();
    return !deps.m_readDependencies.IsEmpty() || !deps.m_writeDependencies.IsEmpty();
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t Job::GetUniqueID() const
{
    return m_id.m_uniqueID;
}



//----------------------------------------------------------------------------------------------------------------------
bool Job::operator<(Job const& rhs) const
{
    return m_priority < rhs.m_priority;
}



//----------------------------------------------------------------------------------------------------------------------
bool Job::Complete()
{
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
JobID Job::GetCompletionDependency() const
{
    return JobID::Invalid;
}