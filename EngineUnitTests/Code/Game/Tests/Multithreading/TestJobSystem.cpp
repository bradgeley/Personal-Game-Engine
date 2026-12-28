// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/Multithreading/JobGraph.h"
#include "Engine/Multithreading/JobSystem.h"
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <mutex>
#include <set>
#include <thread>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// JobSystem Tests
//
namespace TestJobSystem
{
    std::atomic<int> g_liveJobs = 0;       // Jobs constructed and not yet deleted, to catch leaks
    std::atomic<int> g_executedJobs = 0;



    //----------------------------------------------------------------------------------------------------------------------
    struct CountingJob : public Job
    {
        CountingJob() { ++g_liveJobs; }
        virtual ~CountingJob() override { --g_liveJobs; }
        virtual void Execute() override { ++g_executedJobs; }
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Holds its worker thread until released, so jobs posted after it stay queued
    //
    struct BlockingJob : public CountingJob
    {
        explicit BlockingJob(std::atomic<bool>& release) : m_release(release) {}
        virtual void Execute() override
        {
            m_started = true;
            while (!m_release)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            CountingJob::Execute();
        }
        std::atomic<bool>& m_release;
        std::atomic<bool> m_started = false;
    };



    //----------------------------------------------------------------------------------------------------------------------
    class JobSystemTest : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            g_liveJobs = 0;
            g_executedJobs = 0;
        }

        void TearDown() override
        {
            if (m_jobSystem)
            {
                m_jobSystem->Shutdown();
                delete m_jobSystem;
                m_jobSystem = nullptr;
            }
            g_jobSystem = nullptr;
            EXPECT_EQ(g_liveJobs.load(), 0) << "Jobs leaked";
        }

        // threadCount includes the dedicated loading worker if there is one
        void MakeJobSystem(int threadCount, bool dedicatedLoadingWorker)
        {
            JobSystemConfig config;
            config.m_threadCount = threadCount;
            config.m_deditatedLoadingWorker = dedicatedLoadingWorker;
            config.m_numLoadingWorkers = 1; // So one blocking job holds up the whole loading queue
            m_jobSystem = new JobSystem(config);
            g_jobSystem = m_jobSystem;
            m_jobSystem->Startup();
        }

        JobSystem* m_jobSystem = nullptr;
    };



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, PostJobs_ReturnsOneValidIDPerJob)
    {
        MakeJobSystem(3, false);

        std::vector<Job*> jobs;
        for (int i = 0; i < 5; ++i)
        {
            jobs.push_back(new CountingJob());
        }

        std::vector<JobID> ids = m_jobSystem->PostJobs(jobs);
        ASSERT_EQ(ids.size(), 5u) << "Used to return 2N IDs, the first N invalid";

        std::set<uint32_t> unique;
        for (JobID const& id : ids)
        {
            EXPECT_NE(id, JobID::Invalid);
            unique.insert(id.m_uniqueID);
        }
        EXPECT_EQ(unique.size(), 5u);

        EXPECT_TRUE(m_jobSystem->CompleteJobs(ids, true));
        EXPECT_EQ(g_executedJobs.load(), 5);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, CompleteJob_InvalidID_ReturnsImmediately)
    {
        MakeJobSystem(2, false);

        // Blocking on the ID PostJob returns for a refused job used to spin forever
        EXPECT_TRUE(m_jobSystem->CompleteJob(JobID::Invalid, true));

        std::vector<JobID> ids = { JobID::Invalid, JobID::Invalid };
        EXPECT_TRUE(m_jobSystem->CompleteJobs(ids, true));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, TryCancelJob_QueuedJob_DeletesIt)
    {
        MakeJobSystem(1, true); // 0 general workers (the only thread is the loading worker), so general jobs stay queued

        JobID id = m_jobSystem->PostJob(new CountingJob());
        EXPECT_EQ(g_liveJobs.load(), 1);

        EXPECT_TRUE(m_jobSystem->TryCancelJob(id));
        EXPECT_EQ(g_liveJobs.load(), 0) << "Cancelled job leaked";
        EXPECT_EQ(g_executedJobs.load(), 0);
        EXPECT_FALSE(m_jobSystem->TryCancelJob(id)) << "Already cancelled";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, TryCancelLoadingJob_NoDedicatedLoadingWorker_FindsJob)
    {
        MakeJobSystem(0, false); // No workers at all, nothing runs until we help

        // Without a dedicated loading worker, PostLoadingJob uses the general queue
        JobID id = m_jobSystem->PostLoadingJob(new CountingJob());
        EXPECT_TRUE(m_jobSystem->TryCancelLoadingJob(id)) << "Cancel looked only in the (unused) loading queue";
        EXPECT_EQ(g_liveJobs.load(), 0);
        EXPECT_EQ(g_executedJobs.load(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, TryCancelLoadingJobs_CancelsAllQueuedAndDeletesThem)
    {
        MakeJobSystem(1, true); // Just the loading worker

        std::atomic<bool> release = false;
        BlockingJob* blocker = new BlockingJob(release);
        m_jobSystem->PostLoadingJob(blocker);
        while (!blocker->m_started)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // The loading worker is busy, so these all stay queued
        std::vector<JobID> ids;
        for (int i = 0; i < 8; ++i)
        {
            ids.push_back(m_jobSystem->PostLoadingJob(new CountingJob()));
        }
        EXPECT_EQ(g_liveJobs.load(), 9);

        EXPECT_EQ(m_jobSystem->TryCancelLoadingJobs(ids), 8);
        EXPECT_EQ(g_liveJobs.load(), 1) << "Only the blocker should be left (cancelled jobs used to leak)";

        release = true;
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, PostJob_WorksWhenGlobalJobSystemIsNull)
    {
        MakeJobSystem(2, false);
        g_jobSystem = nullptr; // Job IDs used to be generated through g_jobSystem, which crashed here

        JobID id = m_jobSystem->PostJob(new CountingJob());
        EXPECT_NE(id, JobID::Invalid);
        EXPECT_TRUE(m_jobSystem->CompleteJob(id, true));
        EXPECT_EQ(g_executedJobs.load(), 1);
    }



    //----------------------------------------------------------------------------------------------------------------------
    // JobGraph: jobs marked SetRunOnMainThread run on the thread that calls ExecuteJobGraph
    //----------------------------------------------------------------------------------------------------------------------



    //----------------------------------------------------------------------------------------------------------------------
    // The order graph jobs ran in, by the id each job was given
    //
    struct GraphRunLog
    {
        void Add(int jobID)
        {
            std::unique_lock lock(m_mutex);
            m_order.push_back(jobID);
        }

        std::mutex m_mutex;
        std::vector<int> m_order;
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Waits up to timeoutMs for the flag, so a test fails instead of hanging if the job it waits on never runs
    //
    bool WaitForFlag(std::atomic<bool> const& flag, int timeoutMs)
    {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
        while (!flag)
        {
            if (std::chrono::steady_clock::now() > deadline)
            {
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return true;
    }



    //----------------------------------------------------------------------------------------------------------------------
    // Records which thread ran it and when. Graph jobs only wait on each other through shared dependency bits.
    //
    struct GraphJob : public CountingJob
    {
        GraphJob(GraphRunLog& log, int jobID, int priority, uint64_t readDeps, uint64_t writeDeps, bool runOnMainThread) : m_log(log), m_jobID(jobID)
        {
            m_priority = priority;
            m_jobDependencies = JobDependencies(readDeps, writeDeps);
            SetRunOnMainThread(runOnMainThread);
        }

        virtual void Execute() override
        {
            m_ranOnThread = std::this_thread::get_id();
            if (m_flagToWaitFor)
            {
                m_sawFlag = WaitForFlag(*m_flagToWaitFor, 2000);
            }
            m_log.Add(m_jobID);
            if (m_flagToSet)
            {
                *m_flagToSet = true;
            }
            CountingJob::Execute();
        }

        GraphRunLog& m_log;
        int m_jobID = -1;
        std::thread::id m_ranOnThread;
        std::atomic<bool>* m_flagToSet = nullptr;       // Set when this job runs
        std::atomic<bool>* m_flagToWaitFor = nullptr;   // This job waits for it, and records whether it was set in time
        bool m_sawFlag = false;
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Main thread jobs ran on this thread (the one that called ExecuteJobGraph), and worker jobs didn't. Only holds when
    // ExecuteJobGraph isn't asked to help with worker jobs.
    //
    void ExpectRanOnRightThreads(std::vector<GraphJob*> const& jobs)
    {
        std::thread::id thisThread = std::this_thread::get_id();
        for (GraphJob const* job : jobs)
        {
            if (job->GetRunOnMainThread())
            {
                EXPECT_EQ(job->m_ranOnThread, thisThread) << "Main thread job " << job->m_jobID << " ran on a worker";
            }
            else
            {
                EXPECT_NE(job->m_ranOnThread, thisThread) << "Worker job " << job->m_jobID << " ran on the main thread";
            }
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    constexpr uint64_t s_depA = 1 << 0;
    constexpr uint64_t s_depB = 1 << 1;
    constexpr uint64_t s_depC = 1 << 2;



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, ExecuteJobGraph_MainThreadJobs_RunOnCallingThread)
    {
        MakeJobSystem(2, false);

        GraphRunLog log;
        std::vector<GraphJob*> mainThreadJobs;
        std::vector<GraphJob*> workerJobs;
        JobGraph graph;
        for (int i = 0; i < 3; ++i)
        {
            GraphJob* mainThreadJob = new GraphJob(log, i, i, 0, 0, true);
            GraphJob* workerJob = new GraphJob(log, 10 + i, i, 0, 0, false);
            mainThreadJobs.push_back(mainThreadJob);
            workerJobs.push_back(workerJob);
            graph.AddJob(mainThreadJob);
            graph.AddJob(workerJob);
        }

        m_jobSystem->ExecuteJobGraph(graph); // Doesn't help with worker jobs, so those can only run on workers

        std::thread::id thisThread = std::this_thread::get_id();
        for (GraphJob* mainThreadJob : mainThreadJobs)
        {
            EXPECT_EQ(mainThreadJob->m_ranOnThread, thisThread);
        }
        for (GraphJob* workerJob : workerJobs)
        {
            EXPECT_NE(workerJob->m_ranOnThread, thisThread);
        }
        EXPECT_EQ(g_executedJobs.load(), 6);

        graph.Cleanup();
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, ExecuteJobGraph_NoWorkers_MainThreadJobsStillComplete)
    {
        MakeJobSystem(0, false); // A main thread job posted to the workers by mistake would never run

        GraphRunLog log;
        std::vector<GraphJob*> jobs;
        JobGraph graph;
        for (int i = 0; i < 3; ++i)
        {
            GraphJob* job = new GraphJob(log, i, i, 0, 0, true);
            jobs.push_back(job);
            graph.AddJob(job);
        }

        m_jobSystem->ExecuteJobGraph(graph);

        EXPECT_EQ(g_executedJobs.load(), 3);
        ExpectRanOnRightThreads(jobs);
        graph.Cleanup();
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, ExecuteJobGraph_ConflictingMainThreadJobs_RunInPriorityOrder)
    {
        MakeJobSystem(2, false);

        // Added out of priority order, all writing the same thing (like Daley's render systems all writing SCRenderer)
        GraphRunLog log;
        std::vector<GraphJob*> jobs = { new GraphJob(log, 2, 2, 0, s_depA, true), new GraphJob(log, 0, 0, 0, s_depA, true), new GraphJob(log, 1, 1, 0, s_depA, true) };
        JobGraph graph;
        for (GraphJob* job : jobs)
        {
            graph.AddJob(job);
        }

        m_jobSystem->ExecuteJobGraph(graph);

        std::vector<int> expectedOrder = { 0, 1, 2 };
        EXPECT_EQ(log.m_order, expectedOrder);
        ExpectRanOnRightThreads(jobs);
        graph.Cleanup();
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, ExecuteJobGraph_MainThreadAndWorkerJobs_KeepDependencyOrder)
    {
        MakeJobSystem(2, false);

        // Worker writes A -> main thread reads A, writes B -> worker reads B
        GraphRunLog log;
        std::vector<GraphJob*> jobs = { new GraphJob(log, 0, 0, 0, s_depA, false), new GraphJob(log, 1, 1, s_depA, s_depB, true), new GraphJob(log, 2, 2, s_depB, 0, false) };
        JobGraph graph;
        for (GraphJob* job : jobs)
        {
            graph.AddJob(job);
        }

        m_jobSystem->ExecuteJobGraph(graph);

        std::vector<int> expectedOrder = { 0, 1, 2 };
        EXPECT_EQ(log.m_order, expectedOrder);
        ExpectRanOnRightThreads(jobs);
        graph.Cleanup();
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, ExecuteJobGraph_WorkerJobs_PostedBeforeMainThreadJobsRun)
    {
        MakeJobSystem(2, false);

        // The main thread job comes first but only finishes once the worker job has run, which needs the worker job to
        // have been posted before the main thread started on its own jobs
        GraphRunLog log;
        std::atomic<bool> workerJobRan = false;

        GraphJob* mainThreadJob = new GraphJob(log, 0, 0, 0, s_depA, true);
        mainThreadJob->m_flagToWaitFor = &workerJobRan;
        GraphJob* workerJob = new GraphJob(log, 1, 1, 0, s_depB, false);
        workerJob->m_flagToSet = &workerJobRan;

        JobGraph graph;
        graph.AddJob(mainThreadJob);
        graph.AddJob(workerJob);

        m_jobSystem->ExecuteJobGraph(graph);

        EXPECT_TRUE(mainThreadJob->m_sawFlag) << "The worker job didn't run while the main thread job was running";
        ExpectRanOnRightThreads({ mainThreadJob, workerJob });
        graph.Cleanup();
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, ExecuteJobGraph_WorkerJobUnblockedByMainThreadJob_PostedBeforeNextMainThreadJob)
    {
        MakeJobSystem(2, false);

        // Main thread job 0 writes A, which the worker job reads. Main thread job 2 doesn't share anything with the worker
        // job, but only finishes once the worker job has run: the worker job has to be posted as soon as job 0 is done.
        GraphRunLog log;
        std::atomic<bool> workerJobRan = false;

        GraphJob* firstMainThreadJob = new GraphJob(log, 0, 0, 0, s_depA, true);
        GraphJob* workerJob = new GraphJob(log, 1, 1, s_depA, 0, false);
        workerJob->m_flagToSet = &workerJobRan;
        GraphJob* secondMainThreadJob = new GraphJob(log, 2, 2, 0, s_depC, true);
        secondMainThreadJob->m_flagToWaitFor = &workerJobRan;

        JobGraph graph;
        graph.AddJob(firstMainThreadJob);
        graph.AddJob(workerJob);
        graph.AddJob(secondMainThreadJob);

        m_jobSystem->ExecuteJobGraph(graph);

        EXPECT_TRUE(secondMainThreadJob->m_sawFlag) << "The worker job wasn't posted until the main thread ran out of jobs";
        ASSERT_FALSE(log.m_order.empty());
        EXPECT_EQ(log.m_order.front(), 0);
        ExpectRanOnRightThreads({ firstMainThreadJob, workerJob, secondMainThreadJob });
        graph.Cleanup();
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, ExecuteJobGraph_RunTwice_RunsMainThreadJobsEachTime)
    {
        MakeJobSystem(2, false);

        GraphRunLog log;
        std::vector<GraphJob*> jobs = { new GraphJob(log, 0, 0, 0, s_depA, true), new GraphJob(log, 1, 1, 0, s_depA, false) };
        JobGraph graph;
        for (GraphJob* job : jobs)
        {
            graph.AddJob(job);
        }

        m_jobSystem->ExecuteJobGraph(graph);
        ExpectRanOnRightThreads(jobs);
        m_jobSystem->ExecuteJobGraph(graph); // Job graphs are reused, so main thread jobs have to start over each time
        ExpectRanOnRightThreads(jobs);

        EXPECT_EQ(g_executedJobs.load(), 4);
        std::vector<int> expectedOrder = { 0, 1, 0, 1 };
        EXPECT_EQ(log.m_order, expectedOrder);
        graph.Cleanup();
    }




    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(JobSystemTest, PostLoadingJob_SeveralLoadingWorkers_OneSlowJobDoesNotHoldUpTheOthers)
    {
        JobSystemConfig config;
        config.m_threadCount = 2;
        config.m_numLoadingWorkers = 2;
        m_jobSystem = new JobSystem(config);
        g_jobSystem = m_jobSystem;
        m_jobSystem->Startup();

        std::atomic<bool> release = false;
        JobID slowID = m_jobSystem->PostLoadingJob(new BlockingJob(release));
        std::vector<JobID> ids;
        for (int i = 0; i < 5; ++i)
        {
            ids.push_back(m_jobSystem->PostLoadingJob(new CountingJob()));
        }

        // Only waits, because nobody but the loading workers can do these
        auto const giveUpTime = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!m_jobSystem->CompleteJobs(ids, false) && std::chrono::steady_clock::now() < giveUpTime)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        EXPECT_TRUE(ids.empty()) << "Every load waited for the slow one";
        EXPECT_EQ(g_executedJobs.load(), 5);

        release = true;
        EXPECT_TRUE(m_jobSystem->CompleteJob(slowID, true));
    }
}
