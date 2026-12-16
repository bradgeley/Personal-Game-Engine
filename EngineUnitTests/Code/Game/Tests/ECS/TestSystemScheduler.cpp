// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/System.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Multithreading/JobSystem.h"
#include <gtest/gtest.h>
#include <atomic>
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
// SystemScheduler Tests: which threads systems run on when the ECS is multithreaded
//
namespace TestSystemScheduler
{
    //----------------------------------------------------------------------------------------------------------------------
    struct TestComponentA
    {
        int m_value = 0;
    };

    struct TestComponentB
    {
        int m_value = 0;
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Records the thread each phase ran on. Run can be split, so it only records whether any chunk ran on the main thread.
    //
    struct ThreadRecordingSystem : public System
    {
        ThreadRecordingSystem(Name name, bool runOnMainThread, bool writesA, int systemSplittingNumJobs) : System(name), m_writesA(writesA)
        {
            m_runOnMainThread = runOnMainThread;
            m_systemSplittingNumJobs = systemSplittingNumJobs;
        }

        virtual void Startup() override
        {
            if (m_writesA)
            {
                AddWriteDependencies<TestComponentA>();
            }
            else
            {
                AddWriteDependencies<TestComponentB>();
            }
        }

        virtual void PreRun(SystemContext const&) const override
        {
            m_preRunThread = std::this_thread::get_id();
        }

        virtual void Run(SystemContext const&) const override
        {
            m_runThread = std::this_thread::get_id();
            ++m_numRuns;
        }

        virtual void PostRun(SystemContext const&) const override
        {
            m_postRunThread = std::this_thread::get_id();
        }

        bool m_writesA = true;
        mutable std::thread::id m_preRunThread;
        mutable std::thread::id m_runThread;     // The last chunk to run, when split
        mutable std::thread::id m_postRunThread;
        mutable std::atomic<int> m_numRuns = 0;
    };



    //----------------------------------------------------------------------------------------------------------------------
    class SystemSchedulerTest : public ::testing::Test
    {
    protected:

        void TearDown() override
        {
            if (m_ecs)
            {
                m_ecs->Shutdown(); // Deletes the systems
                delete m_ecs;
                m_ecs = nullptr;
                g_ecs = nullptr;
            }
            if (m_jobSystem)
            {
                m_jobSystem->Shutdown();
                delete m_jobSystem;
                m_jobSystem = nullptr;
                g_jobSystem = nullptr;
            }
        }

        // Multithreaded as soon as there's 1 entity, and splitting once there are more than 1
        void MakeMultithreadedECS(int numWorkers)
        {
            JobSystemConfig jobConfig;
            jobConfig.m_threadCount = numWorkers;
            jobConfig.m_deditatedLoadingWorker = false;
            m_jobSystem = new JobSystem(jobConfig);
            g_jobSystem = m_jobSystem;
            m_jobSystem->Startup();

            AdminSystemConfig ecsConfig;
            ecsConfig.m_enableMultithreading = true;
            ecsConfig.m_autoMultithreadingEntityThreshold = 1;
            ecsConfig.m_systemSplittingEntityThreshold = 1;
            m_ecs = new AdminSystem(ecsConfig);
            g_ecs = m_ecs;
            m_ecs->RegisterComponentArray<TestComponentA>();
            m_ecs->RegisterComponentArray<TestComponentB>();
        }

        void StartupWithEntities(int numEntities)
        {
            m_ecs->Startup();
            for (int i = 0; i < numEntities; ++i)
            {
                m_ecs->CreateEntity();
            }
            ASSERT_TRUE(m_ecs->IsAutoMultithreadingActive());
        }

        JobSystem* m_jobSystem = nullptr;
        AdminSystem* m_ecs = nullptr;
    };



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(SystemSchedulerTest, RunOnMainThread_SystemRunsOnMainThread_OthersOnWorkers)
    {
        MakeMultithreadedECS(2);

        ThreadRecordingSystem* mainThreadSystem = new ThreadRecordingSystem("MainThreadSystem", true, true, 1);
        ThreadRecordingSystem* workerSystem = new ThreadRecordingSystem("WorkerSystem", false, false, 1);
        m_ecs->RegisterSystem(mainThreadSystem, 0);
        m_ecs->RegisterSystem(workerSystem, 0);
        StartupWithEntities(1);

        m_ecs->RunFrame(0.016f);

        std::thread::id thisThread = std::this_thread::get_id();
        EXPECT_EQ(mainThreadSystem->m_numRuns.load(), 1);
        EXPECT_EQ(mainThreadSystem->m_preRunThread, thisThread);
        EXPECT_EQ(mainThreadSystem->m_runThread, thisThread);
        EXPECT_EQ(mainThreadSystem->m_postRunThread, thisThread);

        EXPECT_EQ(workerSystem->m_numRuns.load(), 1);
        EXPECT_NE(workerSystem->m_runThread, thisThread);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(SystemSchedulerTest, RunOnMainThread_ConflictingSystems_AllRunOnMainThreadEveryFrame)
    {
        MakeMultithreadedECS(2);

        // Like Daley's render systems: several main thread systems that all write the same thing
        ThreadRecordingSystem* systems[3] = {};
        for (int i = 0; i < 3; ++i)
        {
            systems[i] = new ThreadRecordingSystem("MainThreadSystem", true, true, 1);
            m_ecs->RegisterSystem(systems[i], 0);
        }
        StartupWithEntities(1);

        m_ecs->RunFrame(0.016f);
        m_ecs->RunFrame(0.016f);

        std::thread::id thisThread = std::this_thread::get_id();
        for (ThreadRecordingSystem* system : systems)
        {
            EXPECT_EQ(system->m_numRuns.load(), 2);
            EXPECT_EQ(system->m_runThread, thisThread);
        }
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(SystemSchedulerTest, RunOnMainThread_SplitSystem_PreAndPostRunStayOnMainThread)
    {
        MakeMultithreadedECS(2);

        // Split Run chunks may go to workers (Daley's SInitView culls in Run and only draws in PreRun)
        ThreadRecordingSystem* splitSystem = new ThreadRecordingSystem("SplitMainThreadSystem", true, true, 3);
        m_ecs->RegisterSystem(splitSystem, 0);
        StartupWithEntities(4);
        ASSERT_TRUE(m_ecs->IsSystemSplittingActive());

        m_ecs->RunFrame(0.016f);

        std::thread::id thisThread = std::this_thread::get_id();
        EXPECT_EQ(splitSystem->m_numRuns.load(), 3);
        EXPECT_EQ(splitSystem->m_preRunThread, thisThread);
        EXPECT_EQ(splitSystem->m_postRunThread, thisThread);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(SystemSchedulerTest, RunOnMainThread_NoWorkers_StillRuns)
    {
        MakeMultithreadedECS(0);

        ThreadRecordingSystem* mainThreadSystem = new ThreadRecordingSystem("MainThreadSystem", true, true, 1);
        m_ecs->RegisterSystem(mainThreadSystem, 0);
        StartupWithEntities(1);

        m_ecs->RunFrame(0.016f);

        EXPECT_EQ(mainThreadSystem->m_numRuns.load(), 1);
        EXPECT_EQ(mainThreadSystem->m_runThread, std::this_thread::get_id());
    }
}
