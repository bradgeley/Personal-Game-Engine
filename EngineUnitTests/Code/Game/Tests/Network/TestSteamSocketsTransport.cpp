// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Network/SteamSocketsTransport.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include "Engine/Core/BinaryArchive.h"
#include "Engine/Network/NetworkSystem.h"
#include <gtest/gtest.h>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// SteamSocketsTransport Unit Tests. These are real UDP connections, from this PC to itself.
//
namespace TestSteamSocketsTransport
{
    constexpr int s_stepMilliseconds = 5;
    constexpr float s_stepSeconds = s_stepMilliseconds * 0.001f;
    constexpr float s_maxWaitSeconds = 8.f;
    char const* s_port = "27915";
    char const* s_address = "127.0.0.1:27915";



    //------------------------------------------------------------------------------------------------------------------
    static std::unique_ptr<NetworkSystem> MakeSystem()
    {
        NetworkSystemConfig config;
        config.m_gameName = "TestGame";
        config.m_gameVersion = "1.0";
        return std::make_unique<NetworkSystem>(config, std::make_unique<SteamSocketsTransport>());
    }



    //------------------------------------------------------------------------------------------------------------------
    static BinaryArchive MakeNumberMessage(int number)
    {
        BinaryArchive archive;
        archive.Serialize(number);
        return archive;
    }



    //------------------------------------------------------------------------------------------------------------------
    static int ReadNumber(NetEvent const& event)
    {
        int number = -1;
        BinaryArchive archive(event.m_bytes);
        archive.Serialize(number);
        return number;
    }



    //------------------------------------------------------------------------------------------------------------------
    static void Step(NetworkSystem& a, NetworkSystem& b)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(s_stepMilliseconds));
        a.Update(s_stepSeconds);
        b.Update(s_stepSeconds);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Updates both until the first one has an event
    //
    static bool WaitForEvent(NetworkSystem& waiting, NetworkSystem& other, NetEvent& out_event)
    {
        std::chrono::steady_clock::time_point const start = std::chrono::steady_clock::now();
        while (!waiting.PollEvent(out_event))
        {
            std::chrono::duration<float> const waited = std::chrono::steady_clock::now() - start;
            if (waited.count() > s_maxWaitSeconds)
            {
                return false;
            }
            Step(waiting, other);
        }
        return true;
    }



    //------------------------------------------------------------------------------------------------------------------
    static NetPlayerID JoinAndAccept(NetworkSystem& host, NetworkSystem& client)
    {
        client.Join(s_address, BinaryArchive());
        NetEvent event;
        if (!WaitForEvent(host, client, event) || event.m_type != NetEventType::JoinRequested)
        {
            return s_invalidNetPlayerID;
        }
        NetPlayerID const playerID = host.AcceptJoin(event.m_connectionID);
        if (!WaitForEvent(client, host, event) || event.m_type != NetEventType::Joined)
        {
            return s_invalidNetPlayerID;
        }
        return playerID;
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(SteamSocketsTransport, JoinSendAndHostLeaves)
    {
        std::unique_ptr<NetworkSystem> host = MakeSystem();
        std::unique_ptr<NetworkSystem> client = MakeSystem();
        std::string error;
        ASSERT_TRUE(host->StartHost(s_port, error)) << error;
        NetPlayerID const playerID = JoinAndAccept(*host, *client);
        ASSERT_EQ(playerID, 1);

        NetEvent event;
        EXPECT_TRUE(client->SendToHost(1, MakeNumberMessage(11), NetDelivery::Reliable));
        ASSERT_TRUE(WaitForEvent(*host, *client, event));
        EXPECT_EQ(event.m_playerID, playerID);
        EXPECT_EQ(ReadNumber(event), 11);

        // The biggest message, and the host quits right behind it
        std::vector<uint8_t> bytes(s_maxNetMessageBytes - 100, 42);
        BinaryArchive bigMessage;
        bigMessage.Serialize(bytes);
        EXPECT_TRUE(host->SendToPlayer(playerID, 2, bigMessage, NetDelivery::Reliable));
        host->Leave();
        ASSERT_TRUE(WaitForEvent(*client, *host, event));
        EXPECT_EQ(event.m_type, NetEventType::Message);
        EXPECT_EQ(event.m_bytes, bigMessage.GetBytes());
        ASSERT_TRUE(WaitForEvent(*client, *host, event));
        EXPECT_EQ(event.m_type, NetEventType::Disconnected);
        EXPECT_EQ(event.m_reason, NetDisconnectReason::HostLeft);
        EXPECT_EQ(event.m_details, "");

        // Hosting again on the same port right away works
        ASSERT_TRUE(host->StartHost(s_port, error)) << error;
        ASSERT_EQ(JoinAndAccept(*host, *client), 1);
        host->KickPlayer(1, "Bye");
        ASSERT_TRUE(WaitForEvent(*client, *host, event));
        EXPECT_EQ(event.m_reason, NetDisconnectReason::Kicked);
        EXPECT_EQ(event.m_details, "Bye");
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(SteamSocketsTransport, BadConnection)
    {
        std::unique_ptr<NetworkSystem> host = MakeSystem();
        std::unique_ptr<NetworkSystem> client = MakeSystem();
        std::string error;
        ASSERT_TRUE(host->StartHost(s_port, error)) << error;
        SteamSocketsTransport::SetBadConnection(0.05f, 0.1f);
        NetPlayerID const playerID = JoinAndAccept(*host, *client);

        constexpr int numMessages = 200;
        for (int i = 0; i < numMessages; ++i)
        {
            host->SendToAllPlayers(1, MakeNumberMessage(i), NetDelivery::Reliable);
            host->SendToAllPlayers(2, MakeNumberMessage(i), NetDelivery::Newest);
            Step(*host, *client);
        }

        int nextReliable = 0;
        int lastNewest = -1;
        NetEvent event;
        while (nextReliable < numMessages && WaitForEvent(*client, *host, event))
        {
            int const number = ReadNumber(event);
            if (event.m_messageType == 1)
            {
                EXPECT_EQ(number, nextReliable);
                ++nextReliable;
            }
            else
            {
                EXPECT_GT(number, lastNewest);
                lastNewest = number;
            }
        }
        NetConnectionStats stats;
        bool const hasStats = host->GetConnectionStats(playerID, stats);
        SteamSocketsTransport::SetBadConnection(0.f, 0.f);

        EXPECT_EQ(playerID, 1);
        EXPECT_EQ(nextReliable, numMessages);
        EXPECT_GT(lastNewest, numMessages / 2);
        EXPECT_TRUE(hasStats);
        EXPECT_GT(stats.m_pingSeconds, 0.09f);
        EXPECT_LT(stats.m_pingSeconds, 0.3f);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(SteamSocketsTransport, BadAddresses)
    {
        std::unique_ptr<NetworkSystem> host = MakeSystem();
        std::unique_ptr<NetworkSystem> client = MakeSystem();
        std::string error;
        EXPECT_FALSE(host->StartHost("not a port", error));
        EXPECT_FALSE(error.empty());
        EXPECT_FALSE(host->StartHost("0", error));

        ASSERT_TRUE(host->StartHost(s_port, error)) << error;
        EXPECT_FALSE(client->StartHost(s_port, error)); // The port is taken

        NetEvent event;
        for (std::string const& address : { std::string(""), std::string("nonsense"), std::string("127.0.0.1") })
        {
            client->Join(address, BinaryArchive());
            ASSERT_TRUE(WaitForEvent(*client, *host, event));
            EXPECT_EQ(event.m_type, NetEventType::Disconnected);
            EXPECT_EQ(event.m_reason, NetDisconnectReason::CouldNotConnect);
            EXPECT_EQ(client->GetRole(), NetRole::Offline);
        }
    }
}



#endif // NETWORK_USE_STEAM_SOCKETS
