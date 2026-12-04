// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/Multithreading/JobSystem.h"
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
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
}
