// Bradley Christensen 2022-2026
#include "pch.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Multithreading/JobSystem.h"
#include <gtest/gtest.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>



//----------------------------------------------------------------------------------------------------------------------
// AssetManager Tests
//
// Exercises the AssetManager with fake asset types whose loaders can be held mid-load, so the tests can force
// specific timings: a request while a load is still queued, while it's running on the loading thread, a reload
// while loading, releases mid-flight, shutdown with pending work, etc.
//
// Every test runs under a watchdog. A hang (e.g. a blocking CompleteJob waiting on a job that no longer exists)
// prints the test name and kills the process instead of freezing the run.
//
// Every test checks for leaks at the end: the number of live fake asset instances must be 0 after Shutdown.
//
namespace TestAssetManager
{
    using namespace std::chrono_literals;

    constexpr auto WAIT_TIMEOUT     = 5s;   // Max time to wait for a single condition (load finishing, loader starting, ...)
    constexpr auto WATCHDOG_TIMEOUT = 20s;  // Max time for a whole test, including teardown



    //----------------------------------------------------------------------------------------------------------------------
    // Shared control/instrumentation for the fake loaders. Reset before every test.
    //
    struct LoadControl
    {
        void Reset()
        {
            std::unique_lock lock(m_mutex);
            m_blockedNames.clear();
            m_failLoadNames.clear();
            m_failCompleteNames.clear();
            m_enteredNames.clear();
            m_loadOrder.clear();
            m_loadCalls = 0;
            m_releaseCalls = 0;
            m_liveInstances = 0;
            m_randomDelay = false;
        }

        // Loader for a blocked name waits (on the loading thread) until Unblock is called
        void Block(std::string const& name)
        {
            std::unique_lock lock(m_mutex);
            m_blockedNames.insert(name);
        }

        void Unblock(std::string const& name)
        {
            {
                std::unique_lock lock(m_mutex);
                m_blockedNames.erase(name);
            }
            m_cv.notify_all();
        }

        void UnblockAll()
        {
            {
                std::unique_lock lock(m_mutex);
                m_blockedNames.clear();
            }
            m_cv.notify_all();
        }

        void SetFailLoad(std::string const& name, bool fail)
        {
            std::unique_lock lock(m_mutex);
            if (fail) m_failLoadNames.insert(name);
            else m_failLoadNames.erase(name);
        }

        void SetFailComplete(std::string const& name, bool fail)
        {
            std::unique_lock lock(m_mutex);
            if (fail) m_failCompleteNames.insert(name);
            else m_failCompleteNames.erase(name);
        }

        bool ShouldFailComplete(std::string const& name)
        {
            std::unique_lock lock(m_mutex);
            return m_failCompleteNames.count(name) > 0;
        }

        int GetEnteredCount(std::string const& name)
        {
            std::unique_lock lock(m_mutex);
            auto it = m_enteredNames.find(name);
            return it == m_enteredNames.end() ? 0 : it->second;
        }

        // Called from the loader (any thread). Returns false if this load should fail (loader returns nullptr).
        bool OnLoaderEntered(std::string const& name)
        {
            std::unique_lock lock(m_mutex);
            ++m_enteredNames[name];
            m_loadOrder.push_back(name);
            ++m_loadCalls;
            m_cv.notify_all();
            m_cv.wait(lock, [&] { return m_blockedNames.count(name) == 0; });

            if (m_randomDelay)
            {
                lock.unlock();
                thread_local std::mt19937 rng(std::random_device{}());
                std::this_thread::sleep_for(std::chrono::microseconds(rng() % 200));
                lock.lock();
            }

            return m_failLoadNames.count(name) == 0;
        }

        // Waits (without pumping the asset manager) until the loader for this name has started 'count' times
        bool WaitForLoaderEntered(std::string const& name, int count = 1)
        {
            std::unique_lock lock(m_mutex);
            return m_cv.wait_for(lock, WAIT_TIMEOUT, [&]
            {
                auto it = m_enteredNames.find(name);
                return it != m_enteredNames.end() && it->second >= count;
            });
        }

        std::mutex m_mutex;
        std::condition_variable m_cv;
        std::unordered_set<std::string> m_blockedNames;
        std::unordered_set<std::string> m_failLoadNames;
        std::unordered_set<std::string> m_failCompleteNames;
        std::unordered_map<std::string, int> m_enteredNames;
        std::vector<std::string> m_loadOrder; // Every loader call, in the order the loading thread started them
        std::atomic<int> m_loadCalls = 0;
        std::atomic<int> m_releaseCalls = 0;
        std::atomic<int> m_liveInstances = 0;
        std::atomic<bool> m_randomDelay = false;
    };

    LoadControl g_control;



    //----------------------------------------------------------------------------------------------------------------------
    // Simple asset: all the work happens in Load, like Image
    //
    class FakeAsset : public Asset
    {
    public:

        FakeAsset() { ++g_control.m_liveInstances; }
        virtual ~FakeAsset() override { --g_control.m_liveInstances; }

        static Asset* Load(Name name)
        {
            if (!g_control.OnLoaderEntered(name.ToString()))
            {
                return nullptr;
            }
            FakeAsset* asset = new FakeAsset();
            asset->m_generation = g_control.m_loadCalls.load();
            return asset;
        }

        int m_generation = 0; // Which load call produced this instance, used to tell reloaded instances apart

    protected:

        virtual bool CompleteAsyncLoad() override { return !g_control.ShouldFailComplete(m_name.ToString()); }
        virtual bool CompleteSyncLoad() override { return !g_control.ShouldFailComplete(m_name.ToString()); }
        virtual void ReleaseResources() override { ++g_control.m_releaseCalls; }
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Second simple type, used to check that the same name with a different type is a different asset
    //
    class OtherFakeAsset : public Asset
    {
    public:

        OtherFakeAsset() { ++g_control.m_liveInstances; }
        virtual ~OtherFakeAsset() override { --g_control.m_liveInstances; }

        static Asset* Load(Name name)
        {
            if (!g_control.OnLoaderEntered("other:" + name.ToString()))
            {
                return nullptr;
            }
            return new OtherFakeAsset();
        }

    protected:

        virtual bool CompleteAsyncLoad() override { return true; }
        virtual bool CompleteSyncLoad() override { return true; }
        virtual void ReleaseResources() override { ++g_control.m_releaseCalls; }
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Asset with a load dependency, modeled on TextureAsset: CompleteAsyncLoad kicks off an async load of a FakeAsset
    // named "<name>.dep" and returns false until it is loaded. Holds a ref to the dependency until released.
    //
    class DependentFakeAsset : public Asset
    {
    public:

        DependentFakeAsset() { ++g_control.m_liveInstances; }
        virtual ~DependentFakeAsset() override { --g_control.m_liveInstances; }

        static Asset* Load(Name name)
        {
            if (!g_control.OnLoaderEntered("dependent:" + name.ToString()))
            {
                return nullptr;
            }
            return new DependentFakeAsset();
        }

        static std::string GetDependencyName(std::string const& name) { return name + ".dep"; }

        AssetID m_dependencyID = AssetID::Invalid;

    protected:

        virtual bool CompleteAsyncLoad() override
        {
            if (!g_assetManager->IsValid(m_dependencyID))
            {
                m_dependencyID = g_assetManager->AsyncLoad<FakeAsset>(Name(GetDependencyName(m_name.ToString())));
            }
            return g_assetManager->Get<FakeAsset>(m_dependencyID) != nullptr;
        }

        virtual bool CompleteSyncLoad() override
        {
            m_dependencyID = g_assetManager->LoadSynchronous<FakeAsset>(Name(GetDependencyName(m_name.ToString())));
            return g_assetManager->Get<FakeAsset>(m_dependencyID) != nullptr;
        }

        virtual void ReleaseResources() override
        {
            ++g_control.m_releaseCalls;
            g_assetManager->Release(m_dependencyID);
            m_dependencyID = AssetID::Invalid;
        }

        virtual AssetID GetLoadDependency() const override
        {
            if (g_assetManager->IsValid(m_dependencyID) && g_assetManager->Get<FakeAsset>(m_dependencyID) == nullptr)
            {
                return m_dependencyID;
            }
            return AssetID::Invalid;
        }
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Exposes the dev console command handlers so they can be tested without a dev console or event system
    //
    class TestAssetManager : public AssetManager
    {
    public:

        explicit TestAssetManager(AssetManagerConfig const& config) : AssetManager(config) {}

        using AssetManager::StaticReload;
        using AssetManager::StaticReloadAllAssets;
        using AssetManager::StaticReloadAllAssetsOfType;

        // Test-only cleanup for a future whose job no longer exists, so a failing test doesn't hang the rest of the run
        void ForceForgetFuture(AssetID id)
        {
            m_futureAssets.erase(id);
            DeleteAssetID(id);
        }
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Kills the process if a test takes too long, so a deadlock shows up as a clear failure instead of a frozen run
    //
    class Watchdog
    {
    public:

        void Start(std::string const& testName)
        {
            m_testName = testName;
            m_done = false;
            m_thread = std::thread([this]
            {
                std::unique_lock lock(m_mutex);
                if (!m_cv.wait_for(lock, WATCHDOG_TIMEOUT, [this] { return m_done; }))
                {
                    std::fprintf(stderr, "\n\n[  HANG    ] %s did not finish within %lld seconds (likely a deadlock). Aborting.\n\n",
                        m_testName.c_str(), static_cast<long long>(WATCHDOG_TIMEOUT.count()));
                    std::fflush(stderr);
                    std::fflush(stdout);
                    std::_Exit(3);
                }
            });
        }

        void Stop()
        {
            {
                std::unique_lock lock(m_mutex);
                m_done = true;
            }
            m_cv.notify_all();
            if (m_thread.joinable())
            {
                m_thread.join();
            }
        }

    private:

        std::string m_testName;
        std::thread m_thread;
        std::mutex m_mutex;
        std::condition_variable m_cv;
        bool m_done = false;
    };



    //----------------------------------------------------------------------------------------------------------------------
    // Fixture: fresh JobSystem (with a dedicated loading worker) and AssetManager per test
    //
    class AssetManagerTest : public ::testing::Test
    {
    protected:

        void SetUp() override
        {
            m_watchdog.Start(::testing::UnitTest::GetInstance()->current_test_info()->name());

            g_control.Reset();

            JobSystemConfig jobConfig;
            jobConfig.m_deditatedLoadingWorker = true;
            jobConfig.m_threadCount = 4;
            jobConfig.m_numLoadingWorkers = 1; // So a held load keeps the others waiting in the queue
            g_jobSystem = new JobSystem(jobConfig);
            g_jobSystem->Startup();
            m_jobSystem = g_jobSystem;

            // Startup() is skipped on purpose: it only registers dev console commands, which needs an EventSystem
            m_assetManager = new TestAssetManager(AssetManagerConfig());
            g_assetManager = m_assetManager;
            m_assetManager->RegisterLoader<FakeAsset>(FakeAsset::Load, "FakeAsset");
            m_assetManager->RegisterLoader<OtherFakeAsset>(OtherFakeAsset::Load, "OtherFakeAsset");
            m_assetManager->RegisterLoader<DependentFakeAsset>(DependentFakeAsset::Load, "DependentFakeAsset");
        }

        void TearDown() override
        {
            // Never leave the loading thread stuck, or shutdown would wait on it forever
            g_control.UnblockAll();

            g_jobSystem = m_jobSystem; // In case a test detached it

            if (m_assetManager)
            {
                m_assetManager->Shutdown();
                delete m_assetManager;
                m_assetManager = nullptr;
            }

            m_jobSystem->Shutdown();
            delete m_jobSystem;
            m_jobSystem = nullptr;

            EXPECT_EQ(g_control.m_liveInstances.load(), 0) << "Fake asset instances leaked";

            m_watchdog.Stop();
        }

        // Calls BeginFrame (where async loads complete) until the condition is true or it times out
        bool PumpUntil(std::function<bool()> const& condition)
        {
            auto deadline = std::chrono::steady_clock::now() + WAIT_TIMEOUT;
            while (std::chrono::steady_clock::now() < deadline)
            {
                m_assetManager->BeginFrame();
                if (condition())
                {
                    return true;
                }
                std::this_thread::sleep_for(1ms);
            }
            return false;
        }

        bool PumpUntilLoaded(AssetID id)
        {
            return PumpUntil([&] { return m_assetManager->IsLoaded(id); });
        }

        // Unblocks a name from another thread after a short delay, so the main thread can block on that load
        std::thread UnblockAfter(std::string const& name, std::chrono::milliseconds delay = 50ms)
        {
            return std::thread([name, delay]
            {
                std::this_thread::sleep_for(delay);
                g_control.Unblock(name);
            });
        }

        // Occupies the single loading worker so that loads posted afterwards stay queued (not started)
        void OccupyLoadingWorker()
        {
            g_control.Block("blocker");
            m_blockerID = m_assetManager->AsyncLoad<FakeAsset>("blocker");
            ASSERT_TRUE(g_control.WaitForLoaderEntered("blocker")) << "Loading worker never picked up the blocker";
        }

        void ReleaseLoadingWorker()
        {
            g_control.Unblock("blocker");
        }

        TestAssetManager* m_assetManager = nullptr;
        JobSystem* m_jobSystem = nullptr;
        AssetID m_blockerID = AssetID::Invalid;
        Watchdog m_watchdog;
    };



    //======================================================================================================================
    // Basic synchronous loading
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SyncLoad_LoadsAndReleases)
    {
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");
        ASSERT_TRUE(m_assetManager->IsValid(id));
        EXPECT_TRUE(m_assetManager->IsLoaded(id));
        EXPECT_FALSE(m_assetManager->IsFuture(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);

        FakeAsset const* asset = m_assetManager->Get<FakeAsset>(id);
        ASSERT_NE(asset, nullptr);
        EXPECT_EQ(asset->GetName(), Name("a"));
        EXPECT_EQ(g_control.m_loadCalls.load(), 1);

        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->Get<FakeAsset>(id), nullptr);
        EXPECT_EQ(g_control.m_releaseCalls.load(), 1);
        EXPECT_EQ(g_control.m_liveInstances.load(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SyncLoad_SameNameTwice_SharesIDAndCountsRefs)
    {
        AssetID id1 = m_assetManager->LoadSynchronous<FakeAsset>("a");
        AssetID id2 = m_assetManager->LoadSynchronous<FakeAsset>("a");
        EXPECT_EQ(id1, id2);
        EXPECT_EQ(m_assetManager->GetRefCount(id1), 2u);
        EXPECT_EQ(g_control.m_loadCalls.load(), 1) << "Second request should reuse the loaded asset";

        m_assetManager->Release(id1);
        EXPECT_TRUE(m_assetManager->IsLoaded(id1)) << "Still has one ref";
        m_assetManager->Release(id2);
        EXPECT_FALSE(m_assetManager->IsLoaded(id1));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SameNameDifferentTypes_AreDifferentAssets)
    {
        AssetID fakeID = m_assetManager->LoadSynchronous<FakeAsset>("shared");
        AssetID otherID = m_assetManager->LoadSynchronous<OtherFakeAsset>("shared");
        EXPECT_NE(fakeID, otherID);
        EXPECT_NE(m_assetManager->Get<FakeAsset>(fakeID), nullptr);
        EXPECT_NE(m_assetManager->Get<OtherFakeAsset>(otherID), nullptr);

        m_assetManager->Release(fakeID);
        EXPECT_TRUE(m_assetManager->IsLoaded(otherID)) << "Releasing one type must not affect the other";
        m_assetManager->Release(otherID);
    }



    //======================================================================================================================
    // Basic async loading
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncLoad_CompletesOnBeginFrame)
    {
        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(m_assetManager->IsValid(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);

        ASSERT_TRUE(PumpUntilLoaded(id));
        EXPECT_FALSE(m_assetManager->IsFuture(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);

        FakeAsset const* asset = m_assetManager->Get<FakeAsset>(id);
        ASSERT_NE(asset, nullptr);
        EXPECT_EQ(asset->GetName(), Name("a"));

        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncLoad_NotLoadedUntilBeginFrame)
    {
        // Async loads must only become visible on the main thread, during BeginFrame
        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(g_control.WaitForLoaderEntered("a"));
        std::this_thread::sleep_for(20ms); // Give the job time to finish executing on the loading thread

        EXPECT_TRUE(m_assetManager->IsFuture(id));
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->Get<FakeAsset>(id), nullptr);

        ASSERT_TRUE(PumpUntilLoaded(id));
        m_assetManager->Release(id);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncLoad_TwiceWhilePending_LoadsOnce)
    {
        g_control.Block("a");
        AssetID id1 = m_assetManager->AsyncLoad<FakeAsset>("a");
        AssetID id2 = m_assetManager->AsyncLoad<FakeAsset>("a");
        EXPECT_EQ(id1, id2);
        EXPECT_EQ(m_assetManager->GetRefCount(id1), 2u);

        g_control.Unblock("a");
        ASSERT_TRUE(PumpUntilLoaded(id1));
        EXPECT_EQ(g_control.GetEnteredCount("a"), 1);
        EXPECT_EQ(m_assetManager->GetRefCount(id1), 2u);

        m_assetManager->Release(id1);
        EXPECT_TRUE(m_assetManager->IsLoaded(id1));
        m_assetManager->Release(id2);
        EXPECT_FALSE(m_assetManager->IsLoaded(id1));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncLoad_AfterAlreadyLoaded_ReturnsLoadedImmediately)
    {
        AssetID id1 = m_assetManager->LoadSynchronous<FakeAsset>("a");
        AssetID id2 = m_assetManager->AsyncLoad<FakeAsset>("a");
        EXPECT_EQ(id1, id2);
        EXPECT_TRUE(m_assetManager->IsLoaded(id2));
        EXPECT_EQ(m_assetManager->GetRefCount(id1), 2u);
        EXPECT_EQ(g_control.m_loadCalls.load(), 1);

        m_assetManager->Release(id1);
        m_assetManager->Release(id2);
        EXPECT_FALSE(m_assetManager->IsLoaded(id1));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncLoad_QueuedLoadsRunInPriorityOrder)
    {
        // Lower priority value loads first. Queue them all behind a blocker so they're all waiting at once.
        OccupyLoadingWorker();

        std::vector<std::pair<std::string, int>> requests = { { "p5", 5 }, { "p1", 1 }, { "p9", 9 }, { "p3", 3 }, { "pNeg", -2 }, { "p7", 7 } };
        std::vector<AssetID> ids;
        for (auto const& [name, priority] : requests)
        {
            ids.push_back(m_assetManager->AsyncLoad<FakeAsset>(Name(name), priority));
        }

        ReleaseLoadingWorker();
        ASSERT_TRUE(PumpUntil([&]
        {
            for (AssetID id : ids)
            {
                if (!m_assetManager->IsLoaded(id)) return false;
            }
            return true;
        }));

        std::vector<std::string> expected = { "blocker", "pNeg", "p1", "p3", "p5", "p7", "p9" };
        {
            std::unique_lock lock(g_control.m_mutex);
            EXPECT_EQ(g_control.m_loadOrder, expected);
        }

        for (AssetID id : ids)
        {
            m_assetManager->Release(id);
        }
        m_assetManager->Release(m_blockerID);
    }



    //======================================================================================================================
    // Sync requests racing an async load
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SyncLoad_WhileAsyncQueued_CancelsJobAndLoadsNow)
    {
        OccupyLoadingWorker();

        AssetID asyncID = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(m_assetManager->IsFuture(asyncID));

        AssetID syncID = m_assetManager->LoadSynchronous<FakeAsset>("a");
        EXPECT_EQ(asyncID, syncID) << "Sync load should take over the pending async request's ID";
        EXPECT_TRUE(m_assetManager->IsLoaded(syncID));
        EXPECT_FALSE(m_assetManager->IsFuture(syncID));
        EXPECT_EQ(m_assetManager->GetRefCount(syncID), 2u) << "One ref from the async request, one from the sync request";

        ReleaseLoadingWorker();
        ASSERT_TRUE(PumpUntilLoaded(m_blockerID));
        EXPECT_EQ(g_control.GetEnteredCount("a"), 1) << "The queued async job should have been cancelled, not run";

        m_assetManager->Release(syncID);
        m_assetManager->Release(asyncID);
        m_assetManager->Release(m_blockerID);
        EXPECT_FALSE(m_assetManager->IsLoaded(syncID));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SyncLoad_WhileAsyncInProgress_WaitsAndShares)
    {
        g_control.Block("a");
        AssetID asyncID = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(g_control.WaitForLoaderEntered("a"));

        // The loader is now running on the loading thread, so the job can't be cancelled. LoadSynchronous has to wait.
        std::thread unblocker = UnblockAfter("a");
        AssetID syncID = m_assetManager->LoadSynchronous<FakeAsset>("a");
        unblocker.join();

        EXPECT_EQ(asyncID, syncID);
        EXPECT_TRUE(m_assetManager->IsLoaded(syncID));
        EXPECT_EQ(m_assetManager->GetRefCount(syncID), 2u);
        EXPECT_EQ(g_control.GetEnteredCount("a"), 1) << "Should reuse the in-flight load, not load twice";

        m_assetManager->Release(syncID);
        m_assetManager->Release(asyncID);
        EXPECT_FALSE(m_assetManager->IsLoaded(syncID));
    }



    //======================================================================================================================
    // Releasing while a load is in flight
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Release_WhileAsyncQueued_CancelsWithoutLoading)
    {
        OccupyLoadingWorker();

        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(m_assetManager->IsFuture(id));

        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsFuture(id));
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 0u);

        ReleaseLoadingWorker();
        ASSERT_TRUE(PumpUntilLoaded(m_blockerID));
        EXPECT_EQ(g_control.GetEnteredCount("a"), 0) << "Cancelled load should never have run";

        // Requesting it again afterwards should work normally, with a fresh load
        AssetID id2 = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(PumpUntilLoaded(id2));
        EXPECT_EQ(m_assetManager->GetRefCount(id2), 1u);

        m_assetManager->Release(id2);
        m_assetManager->Release(m_blockerID);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Release_WhileAsyncInProgress_WaitsThenUnloads)
    {
        g_control.Block("a");
        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(g_control.WaitForLoaderEntered("a"));

        std::thread unblocker = UnblockAfter("a");
        m_assetManager->Release(id);
        unblocker.join();

        EXPECT_FALSE(m_assetManager->IsFuture(id));
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 0u);
        EXPECT_EQ(g_control.m_liveInstances.load(), 0) << "The instance that finished loading should have been destroyed";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Release_OneOfTwoRefsWhilePending_StillCompletes)
    {
        g_control.Block("a");
        AssetID id1 = m_assetManager->AsyncLoad<FakeAsset>("a");
        AssetID id2 = m_assetManager->AsyncLoad<FakeAsset>("a");

        m_assetManager->Release(id1);
        EXPECT_TRUE(m_assetManager->IsFuture(id2)) << "Other requester still wants it";
        EXPECT_EQ(m_assetManager->GetRefCount(id2), 1u);

        g_control.Unblock("a");
        ASSERT_TRUE(PumpUntilLoaded(id2));
        EXPECT_EQ(m_assetManager->GetRefCount(id2), 1u);

        m_assetManager->Release(id2);
        EXPECT_FALSE(m_assetManager->IsLoaded(id2));
    }



    //======================================================================================================================
    // Reloading
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncReload_LoadedAsset_KeepsIDAndRefCount_NewInstance)
    {
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");
        m_assetManager->LoadSynchronous<FakeAsset>("a"); // 2 refs
        int firstGeneration = m_assetManager->Get<FakeAsset>(id)->m_generation;

        EXPECT_TRUE(m_assetManager->AsyncReload<FakeAsset>(id));
        EXPECT_TRUE(m_assetManager->IsFuture(id)) << "Reload should unload and start a new async load";
        EXPECT_EQ(m_assetManager->GetRefCount(id), 2u) << "Reload must not change the ref count";

        ASSERT_TRUE(PumpUntilLoaded(id));
        FakeAsset const* reloaded = m_assetManager->Get<FakeAsset>(id);
        ASSERT_NE(reloaded, nullptr);
        EXPECT_NE(reloaded->m_generation, firstGeneration) << "Should be a freshly loaded instance";
        EXPECT_EQ(m_assetManager->GetRefCount(id), 2u);
        EXPECT_EQ(g_control.m_liveInstances.load(), 1) << "Old instance should have been destroyed";

        m_assetManager->Release(id);
        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncReload_WhilePending_DoesNotStartSecondLoad)
    {
        g_control.Block("a");
        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(g_control.WaitForLoaderEntered("a"));

        EXPECT_TRUE(m_assetManager->AsyncReload<FakeAsset>(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);

        g_control.Unblock("a");
        ASSERT_TRUE(PumpUntilLoaded(id));
        EXPECT_EQ(g_control.GetEnteredCount("a"), 1);

        m_assetManager->Release(id);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncReload_ThenReleaseBeforeItCompletes_CleansUp)
    {
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");

        g_control.Block("a");
        ASSERT_TRUE(m_assetManager->AsyncReload<FakeAsset>(id));
        ASSERT_TRUE(g_control.WaitForLoaderEntered("a", 2));

        std::thread unblocker = UnblockAfter("a");
        m_assetManager->Release(id);
        unblocker.join();

        EXPECT_FALSE(m_assetManager->IsFuture(id));
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(g_control.m_liveInstances.load(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncReload_ThenSyncLoadBeforeItCompletes_Shares)
    {
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");

        g_control.Block("a");
        ASSERT_TRUE(m_assetManager->AsyncReload<FakeAsset>(id));
        ASSERT_TRUE(g_control.WaitForLoaderEntered("a", 2));

        std::thread unblocker = UnblockAfter("a");
        AssetID syncID = m_assetManager->LoadSynchronous<FakeAsset>("a");
        unblocker.join();

        EXPECT_EQ(syncID, id);
        EXPECT_TRUE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 2u);
        EXPECT_EQ(g_control.m_liveInstances.load(), 1);

        m_assetManager->Release(id);
        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, AsyncReload_UnknownID_ReturnsFalse)
    {
        EXPECT_FALSE(m_assetManager->AsyncReload<FakeAsset>(AssetID(12345)));
        EXPECT_FALSE(m_assetManager->AsyncReload<FakeAsset>(AssetID::Invalid));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, ReloadConsoleCommand_NotLoadedAsset_ReturnsFalse)
    {
        NamedProperties params;
        params.Set<std::string>("type", "FakeAsset");
        params.Set<std::string>("name", "neverLoaded");
        EXPECT_FALSE(TestAssetManager::StaticReload(params));
        EXPECT_EQ(g_control.m_loadCalls.load(), 0);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, ReloadConsoleCommand_LoadedAsset_Reloads)
    {
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");

        NamedProperties params;
        params.Set<std::string>("type", "FakeAsset");
        params.Set<std::string>("name", "a");
        EXPECT_TRUE(TestAssetManager::StaticReload(params));

        ASSERT_TRUE(PumpUntilLoaded(id));
        EXPECT_EQ(g_control.GetEnteredCount("a"), 2);
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);

        m_assetManager->Release(id);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, ReloadAllOfTypeConsoleCommand_OnlyReloadsThatType)
    {
        AssetID a = m_assetManager->LoadSynchronous<FakeAsset>("a");
        AssetID b = m_assetManager->LoadSynchronous<FakeAsset>("b");
        AssetID other = m_assetManager->LoadSynchronous<OtherFakeAsset>("a");

        NamedProperties params;
        params.Set<std::string>("type", "FakeAsset");
        TestAssetManager::StaticReloadAllAssetsOfType(params);

        ASSERT_TRUE(PumpUntil([&] { return m_assetManager->IsLoaded(a) && m_assetManager->IsLoaded(b); }));
        EXPECT_EQ(g_control.GetEnteredCount("a"), 2);
        EXPECT_EQ(g_control.GetEnteredCount("b"), 2);
        EXPECT_EQ(g_control.GetEnteredCount("other:a"), 1);
        EXPECT_EQ(m_assetManager->GetRefCount(a), 1u);
        EXPECT_EQ(m_assetManager->GetRefCount(other), 1u);

        m_assetManager->Release(a);
        m_assetManager->Release(b);
        m_assetManager->Release(other);
    }



    //======================================================================================================================
    // Ref counting edge cases
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Release_InvalidOrUnknownID_IsNoOp)
    {
        m_assetManager->Release(AssetID::Invalid);
        m_assetManager->Release(AssetID(12345));
        EXPECT_EQ(m_assetManager->GetRefCount(AssetID::Invalid), 0u);
        EXPECT_EQ(m_assetManager->GetRefCount(AssetID(12345)), 0u);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, OverRelease_DoesNotBreakLaterLoads)
    {
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");
        m_assetManager->Release(id);
        m_assetManager->Release(id); // One too many
        EXPECT_EQ(m_assetManager->GetRefCount(id), 0u);

        AssetID id2 = m_assetManager->LoadSynchronous<FakeAsset>("a");
        EXPECT_EQ(m_assetManager->GetRefCount(id2), 1u);
        m_assetManager->Release(id2);
        EXPECT_FALSE(m_assetManager->IsLoaded(id2)) << "A single release should unload after a fresh load";
    }



    //======================================================================================================================
    // Load failures
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SyncLoad_LoaderReturnsNull_ReturnsInvalidAndCanRetry)
    {
        g_control.SetFailLoad("a", true);
        AssetID failed = m_assetManager->LoadSynchronous<FakeAsset>("a");
        EXPECT_FALSE(m_assetManager->IsValid(failed));

        g_control.SetFailLoad("a", false);
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");
        ASSERT_TRUE(m_assetManager->IsValid(id));
        EXPECT_TRUE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);
        m_assetManager->Release(id);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SyncLoad_CompleteSyncLoadFails_ReleasesAndDeletesAsset)
    {
        g_control.SetFailComplete("a", true);
        AssetID id = m_assetManager->LoadSynchronous<FakeAsset>("a");
        EXPECT_FALSE(m_assetManager->IsValid(id));
        EXPECT_EQ(g_control.m_releaseCalls.load(), 1);
        EXPECT_EQ(g_control.m_liveInstances.load(), 0) << "Failed asset must be deleted";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, SyncLoad_FailsAfterTakingOverQueuedAsync_LeavesNoStaleID)
    {
        OccupyLoadingWorker();

        AssetID asyncID = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(m_assetManager->IsFuture(asyncID));

        g_control.SetFailLoad("a", true);
        AssetID syncID = m_assetManager->LoadSynchronous<FakeAsset>("a");
        EXPECT_FALSE(m_assetManager->IsValid(syncID));
        EXPECT_FALSE(m_assetManager->IsFuture(asyncID));
        EXPECT_FALSE(m_assetManager->IsLoaded(asyncID));

        // A new request must actually load, not hand back the dead ID that is neither loaded nor future
        g_control.SetFailLoad("a", false);
        ReleaseLoadingWorker();
        AssetID retryID = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(PumpUntilLoaded(retryID));

        m_assetManager->Release(retryID);
        m_assetManager->Release(m_blockerID);
    }



    //======================================================================================================================
    // Dependencies (TextureAsset/Font style)
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Dependency_AsyncLoad_LoadsChainAndReleasesDependency)
    {
        AssetID id = m_assetManager->AsyncLoad<DependentFakeAsset>("d");
        ASSERT_TRUE(PumpUntilLoaded(id));

        DependentFakeAsset const* asset = m_assetManager->Get<DependentFakeAsset>(id);
        ASSERT_NE(asset, nullptr);
        AssetID depID = asset->m_dependencyID;
        EXPECT_TRUE(m_assetManager->IsLoaded(depID));
        EXPECT_EQ(m_assetManager->GetRefCount(depID), 1u);

        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
        EXPECT_FALSE(m_assetManager->IsLoaded(depID)) << "Dependency should unload with its owner";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Dependency_SyncLoad_LoadsChain)
    {
        AssetID id = m_assetManager->LoadSynchronous<DependentFakeAsset>("d");
        ASSERT_TRUE(m_assetManager->IsLoaded(id));
        AssetID depID = m_assetManager->Get<DependentFakeAsset>(id)->m_dependencyID;
        EXPECT_TRUE(m_assetManager->IsLoaded(depID));
        EXPECT_EQ(g_control.GetEnteredCount(DependentFakeAsset::GetDependencyName("d")), 1) << "CompleteSyncLoad should see the asset's name";

        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(depID));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Dependency_SharedBetweenTwoOwners_StaysUntilBothReleased)
    {
        // Two dependents can't share a dependency name here, so load the dependency directly as a second owner instead
        AssetID id = m_assetManager->AsyncLoad<DependentFakeAsset>("d");
        ASSERT_TRUE(PumpUntilLoaded(id));
        AssetID depID = m_assetManager->Get<DependentFakeAsset>(id)->m_dependencyID;

        AssetID directDepID = m_assetManager->LoadSynchronous<FakeAsset>(Name(DependentFakeAsset::GetDependencyName("d")));
        EXPECT_EQ(directDepID, depID);
        EXPECT_EQ(m_assetManager->GetRefCount(depID), 2u);

        m_assetManager->Release(id);
        EXPECT_TRUE(m_assetManager->IsLoaded(depID));
        m_assetManager->Release(directDepID);
        EXPECT_FALSE(m_assetManager->IsLoaded(depID));
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Dependency_ReleaseWhileDependencyStillLoading_NoLeak)
    {
        // Owner finishes Execute but its dependency is held on the loading thread, then the owner is released
        g_control.Block(DependentFakeAsset::GetDependencyName("d"));
        AssetID id = m_assetManager->AsyncLoad<DependentFakeAsset>("d");
        ASSERT_TRUE(g_control.WaitForLoaderEntered("dependent:d"));

        // Pump until the dependency load has been kicked off by the owner's CompleteAsyncLoad
        ASSERT_TRUE(PumpUntil([&] { return g_control.GetEnteredCount(DependentFakeAsset::GetDependencyName("d")) > 0; }));

        std::thread unblocker = UnblockAfter(DependentFakeAsset::GetDependencyName("d"));
        m_assetManager->Release(id);
        unblocker.join();

        EXPECT_FALSE(m_assetManager->IsFuture(id));
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
    }



    //======================================================================================================================
    // No job system
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, NoJobSystem_AsyncLoadFallsBackToSync_WithOneRef)
    {
        g_jobSystem = nullptr; // Restored in TearDown

        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        EXPECT_TRUE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);

        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(id)) << "A single release should unload it";
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, NoJobSystem_AsyncReload_KeepsRefCount)
    {
        g_jobSystem = nullptr; // Restored in TearDown

        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        EXPECT_TRUE(m_assetManager->AsyncReload<FakeAsset>(id));
        EXPECT_TRUE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);
        EXPECT_EQ(g_control.GetEnteredCount("a"), 2);

        m_assetManager->Release(id);
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
    }



    //======================================================================================================================
    // Cancel and shutdown
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, TryCancelAsyncLoad_QueuedLoad_LeavesConsistentState)
    {
        OccupyLoadingWorker();

        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        EXPECT_TRUE(m_assetManager->TryCancelAsyncLoad(id));

        // After a successful cancel the asset should be neither pending nor loaded. If it is still marked as a future,
        // nothing will ever complete it, and a later Release/LoadSynchronous/Shutdown will block on a job that no longer exists.
        bool stuckAsFuture = m_assetManager->IsFuture(id);
        EXPECT_FALSE(stuckAsFuture) << "Cancelled load is still registered as a future; Release/LoadSynchronous/Shutdown on it would hang";
        EXPECT_FALSE(m_assetManager->IsLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 0u) << "Cancel should drop the ID and its refs";

        ReleaseLoadingWorker();
        ASSERT_TRUE(PumpUntilLoaded(m_blockerID));
        m_assetManager->Release(m_blockerID);
        EXPECT_EQ(g_control.GetEnteredCount("a"), 0) << "Cancelled load should never have run";

        if (stuckAsFuture)
        {
            // Already reported above. Clean up so TearDown's Shutdown doesn't block forever on the dead job.
            m_assetManager->ForceForgetFuture(id);
            return;
        }

        // The caller's stale ref must be harmless, and must not hang
        m_assetManager->Release(id);
        EXPECT_EQ(m_assetManager->Get<FakeAsset>(id), nullptr);

        // Requesting the asset again starts a fresh load
        AssetID id2 = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(PumpUntilLoaded(id2));
        EXPECT_EQ(m_assetManager->GetRefCount(id2), 1u);
        m_assetManager->Release(id2);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, TryCancelAsyncLoad_InProgressLoad_ReturnsFalseAndStillCompletes)
    {
        g_control.Block("a");
        AssetID id = m_assetManager->AsyncLoad<FakeAsset>("a");
        ASSERT_TRUE(g_control.WaitForLoaderEntered("a"));

        EXPECT_FALSE(m_assetManager->TryCancelAsyncLoad(id)) << "A load already running on the loading thread can't be cancelled";
        EXPECT_TRUE(m_assetManager->IsFuture(id));

        g_control.Unblock("a");
        ASSERT_TRUE(PumpUntilLoaded(id));
        EXPECT_EQ(m_assetManager->GetRefCount(id), 1u);
        m_assetManager->Release(id);
    }



    //----------------------------------------------------------------------------------------------------------------------
    TEST_F(AssetManagerTest, Shutdown_WithQueuedAndInProgressLoads_NoHangNoLeak)
    {
        g_control.Block("inProgress");
        m_assetManager->AsyncLoad<FakeAsset>("inProgress");
        ASSERT_TRUE(g_control.WaitForLoaderEntered("inProgress"));

        for (int i = 0; i < 10; ++i)
        {
            m_assetManager->AsyncLoad<FakeAsset>(Name("queued" + std::to_string(i)));
        }
        m_assetManager->AsyncLoad<DependentFakeAsset>("dependent");
        m_assetManager->LoadSynchronous<FakeAsset>("loaded");

        std::thread unblocker = UnblockAfter("inProgress");
        m_assetManager->Shutdown();
        unblocker.join();

        EXPECT_EQ(g_control.m_liveInstances.load(), 0);

        delete m_assetManager;
        m_assetManager = nullptr;
    }



    //======================================================================================================================
    // Stress
    //======================================================================================================================

    //----------------------------------------------------------------------------------------------------------------------
    // Random mix of sync loads, async loads, releases, reloads and frames, checked against a simple model of the ref
    // counts. Loaders sleep a random amount so the loading thread finishes at varying points relative to the main thread.
    //
    TEST_F(AssetManagerTest, Stress_RandomRequestsMatchRefCountModel)
    {
        g_control.m_randomDelay = true;

        constexpr int NUM_NAMES = 12;
        constexpr int NUM_OPS = 3000;
        std::mt19937 rng(1234);

        struct Expected
        {
            uint32_t m_refs = 0;
            AssetID m_id = AssetID::Invalid;
        };
        Expected expected[NUM_NAMES];

        auto nameOf = [](int i) { return Name("stress" + std::to_string(i)); };

        for (int op = 0; op < NUM_OPS; ++op)
        {
            int i = static_cast<int>(rng() % NUM_NAMES);
            Expected& e = expected[i];
            int action = static_cast<int>(rng() % 100);

            if (action < 35)
            {
                AssetID id = m_assetManager->AsyncLoad<FakeAsset>(nameOf(i));
                ASSERT_TRUE(m_assetManager->IsValid(id)) << "op " << op;
                if (e.m_refs > 0)
                {
                    ASSERT_EQ(id, e.m_id) << "op " << op << ": same name should keep its ID while referenced";
                }
                e.m_id = id;
                ++e.m_refs;
            }
            else if (action < 45)
            {
                AssetID id = m_assetManager->LoadSynchronous<FakeAsset>(nameOf(i));
                ASSERT_TRUE(m_assetManager->IsValid(id)) << "op " << op;
                if (e.m_refs > 0)
                {
                    ASSERT_EQ(id, e.m_id) << "op " << op;
                }
                ASSERT_TRUE(m_assetManager->IsLoaded(id)) << "op " << op << ": LoadSynchronous must return a loaded asset";
                e.m_id = id;
                ++e.m_refs;
            }
            else if (action < 80)
            {
                if (e.m_refs > 0)
                {
                    m_assetManager->Release(e.m_id);
                    --e.m_refs;
                    if (e.m_refs == 0)
                    {
                        ASSERT_FALSE(m_assetManager->IsLoaded(e.m_id)) << "op " << op;
                        ASSERT_FALSE(m_assetManager->IsFuture(e.m_id)) << "op " << op;
                        e.m_id = AssetID::Invalid;
                    }
                }
            }
            else if (action < 88)
            {
                if (e.m_refs > 0)
                {
                    ASSERT_TRUE(m_assetManager->AsyncReload<FakeAsset>(e.m_id)) << "op " << op;
                }
            }
            else
            {
                m_assetManager->BeginFrame();
            }

            // Check every name's ref count against the model after every op
            for (int n = 0; n < NUM_NAMES; ++n)
            {
                if (expected[n].m_refs > 0)
                {
                    ASSERT_EQ(m_assetManager->GetRefCount(expected[n].m_id), expected[n].m_refs) << "op " << op << ", name " << n;
                    ASSERT_TRUE(m_assetManager->IsLoaded(expected[n].m_id) || m_assetManager->IsFuture(expected[n].m_id)) << "op " << op << ", name " << n;
                }
            }
        }

        // Everything still referenced should finish loading
        ASSERT_TRUE(PumpUntil([&]
        {
            for (Expected const& e : expected)
            {
                if (e.m_refs > 0 && !m_assetManager->IsLoaded(e.m_id))
                {
                    return false;
                }
            }
            return true;
        }));

        int expectedLive = 0;
        for (Expected const& e : expected)
        {
            expectedLive += (e.m_refs > 0) ? 1 : 0;
        }
        EXPECT_EQ(g_control.m_liveInstances.load(), expectedLive) << "Exactly one instance per referenced name";

        for (Expected& e : expected)
        {
            while (e.m_refs > 0)
            {
                m_assetManager->Release(e.m_id);
                --e.m_refs;
            }
            EXPECT_FALSE(m_assetManager->IsLoaded(e.m_id));
        }
        EXPECT_EQ(g_control.m_liveInstances.load(), 0);
    }
}
