// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Network/NetworkSystem.h"
#include "Engine/Network/SimulatedTransport.h"
#include <gtest/gtest.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// NetworkSystem Unit Tests, over a simulated connection
//
namespace TestNetworkSystem
{
    constexpr float s_stepSeconds = 1.f / 60.f;
    constexpr uint8_t s_testMessageType = 7;
    char const* s_address = "host";



    //------------------------------------------------------------------------------------------------------------------
    static NetworkSystemConfig MakeConfig(std::string const& version = "1.0")
    {
        NetworkSystemConfig config;
        config.m_gameName = "TestGame";
        config.m_gameVersion = version;
        config.m_maxPlayers = 4;
        config.m_joinTimeoutSeconds = 5.f;
        return config;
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
        EXPECT_FALSE(archive.HasError()) << archive.GetError();
        return number;
    }



    //------------------------------------------------------------------------------------------------------------------
    static std::vector<NetEvent> PollAll(NetworkSystem& system)
    {
        std::vector<NetEvent> events;
        NetEvent event;
        while (system.PollEvent(event))
        {
            events.push_back(event);
        }
        return events;
    }



    //------------------------------------------------------------------------------------------------------------------
    // A host and some clients in one program
    //
    struct TestSession
    {
        explicit TestSession(SimulatedNetworkSettings const& settings = SimulatedNetworkSettings()) : m_network(settings)
        {
            m_host = MakeSystem();
            std::string error;
            EXPECT_TRUE(m_host->StartHost(s_address, error)) << error;
        }

        std::unique_ptr<NetworkSystem> MakeSystem(std::string const& version = "1.0")
        {
            return std::make_unique<NetworkSystem>(MakeConfig(version), std::make_unique<SimulatedTransport>(m_network));
        }

        void Step(std::vector<NetworkSystem*> const& clients, float seconds)
        {
            for (float elapsed = 0.f; elapsed < seconds; elapsed += s_stepSeconds)
            {
                m_network.Update(s_stepSeconds);
                m_host->Update(s_stepSeconds);
                for (NetworkSystem* client : clients)
                {
                    client->Update(s_stepSeconds);
                }
            }
        }

        // Joins with the host saying yes, and polls the events that come with it
        NetPlayerID JoinAndAccept(NetworkSystem& client)
        {
            client.Join(s_address, BinaryArchive());
            Step({ &client }, 1.f);
            NetPlayerID playerID = s_invalidNetPlayerID;
            for (NetEvent const& event : PollAll(*m_host))
            {
                if (event.m_type == NetEventType::JoinRequested)
                {
                    playerID = m_host->AcceptJoin(event.m_connectionID);
                }
            }
            Step({ &client }, 1.f);
            PollAll(client);
            return playerID;
        }

        SimulatedNetwork m_network; // First, so it outlives the transports
        std::unique_ptr<NetworkSystem> m_host;
    };



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, JoinThenSendBothWays)
    {
        SimulatedNetworkSettings settings;
        settings.m_latencySeconds = 0.05f;
        TestSession session(settings);
        std::unique_ptr<NetworkSystem> client = session.MakeSystem();

        std::string inviteCode = "secret";
        BinaryArchive joinData;
        joinData.Serialize(inviteCode);
        client->Join(s_address, joinData);
        EXPECT_EQ(client->GetRole(), NetRole::Joining);
        session.Step({ client.get() }, 0.5f);

        std::vector<NetEvent> hostEvents = PollAll(*session.m_host);
        ASSERT_EQ(hostEvents.size(), 1u);
        EXPECT_EQ(hostEvents[0].m_type, NetEventType::JoinRequested);
        std::string receivedCode;
        BinaryArchive reader(hostEvents[0].m_bytes);
        reader.Serialize(receivedCode);
        EXPECT_EQ(receivedCode, "secret");

        // Not a player until the host says so
        EXPECT_EQ(client->GetRole(), NetRole::Joining);
        EXPECT_FALSE(client->SendToHost(s_testMessageType, MakeNumberMessage(1), NetDelivery::Reliable));
        EXPECT_EQ(session.m_host->GetNumPlayers(), 1);

        NetPlayerID const playerID = session.m_host->AcceptJoin(hostEvents[0].m_connectionID);
        EXPECT_EQ(playerID, 1);
        EXPECT_EQ(session.m_host->GetNumPlayers(), 2);
        session.Step({ client.get() }, 0.5f);

        std::vector<NetEvent> clientEvents = PollAll(*client);
        ASSERT_EQ(clientEvents.size(), 1u);
        EXPECT_EQ(clientEvents[0].m_type, NetEventType::Joined);
        EXPECT_EQ(client->GetRole(), NetRole::Client);
        EXPECT_EQ(client->GetLocalPlayerID(), playerID);

        EXPECT_TRUE(client->SendToHost(s_testMessageType, MakeNumberMessage(11), NetDelivery::Reliable));
        EXPECT_TRUE(session.m_host->SendToPlayer(playerID, s_testMessageType, MakeNumberMessage(22), NetDelivery::Newest));
        session.Step({ client.get() }, 0.5f);

        hostEvents = PollAll(*session.m_host);
        clientEvents = PollAll(*client);
        ASSERT_EQ(hostEvents.size(), 1u);
        ASSERT_EQ(clientEvents.size(), 1u);
        EXPECT_EQ(hostEvents[0].m_type, NetEventType::Message);
        EXPECT_EQ(hostEvents[0].m_playerID, playerID);
        EXPECT_EQ(hostEvents[0].m_messageType, s_testMessageType);
        EXPECT_EQ(ReadNumber(hostEvents[0]), 11);
        EXPECT_EQ(clientEvents[0].m_playerID, s_hostNetPlayerID);
        EXPECT_EQ(ReadNumber(clientEvents[0]), 22);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, BadConnection)
    {
        SimulatedNetworkSettings settings;
        settings.m_latencySeconds = 0.1f;
        settings.m_jitterSeconds = 0.08f;
        settings.m_lossChance = 0.2f;
        TestSession session(settings);
        std::unique_ptr<NetworkSystem> client = session.MakeSystem();
        client->Join(s_address, BinaryArchive());
        session.Step({ client.get() }, 3.f);
        std::vector<NetEvent> const joinEvents = PollAll(*session.m_host);
        ASSERT_EQ(joinEvents.size(), 1u);
        session.m_host->AcceptJoin(joinEvents[0].m_connectionID);

        // Sent right behind the welcome, so some of these overtake it
        constexpr int numMessages = 300;
        for (int i = 0; i < numMessages; ++i)
        {
            session.m_host->SendToAllPlayers(1, MakeNumberMessage(i), NetDelivery::Reliable);
            session.m_host->SendToAllPlayers(2, MakeNumberMessage(i), NetDelivery::Newest);
            session.m_host->SendToAllPlayers(3, MakeNumberMessage(i), NetDelivery::Unreliable);
            session.Step({ client.get() }, s_stepSeconds);
        }
        session.Step({ client.get() }, 5.f);
        ASSERT_EQ(client->GetRole(), NetRole::Client);

        int nextReliable = 0;
        int lastNewest = -1;
        int numNewest = 0;
        int numUnreliable = 0;
        int highestUnreliable = -1;
        bool wasUnreliableOutOfOrder = false;
        for (NetEvent const& event : PollAll(*client))
        {
            if (event.m_type != NetEventType::Message)
            {
                continue;
            }
            int const number = ReadNumber(event);
            if (event.m_messageType == 1)
            {
                EXPECT_EQ(number, nextReliable);
                ++nextReliable;
            }
            else if (event.m_messageType == 2)
            {
                EXPECT_GT(number, lastNewest);
                lastNewest = number;
                ++numNewest;
            }
            else
            {
                wasUnreliableOutOfOrder |= (number < highestUnreliable);
                highestUnreliable = std::max(highestUnreliable, number);
                ++numUnreliable;
            }
        }
        EXPECT_EQ(nextReliable, numMessages);
        EXPECT_GT(numNewest, 50);
        EXPECT_LT(numNewest, numUnreliable); // The late ones were dropped
        EXPECT_LT(numUnreliable, numMessages);
        EXPECT_TRUE(wasUnreliableOutOfOrder);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, OtherVersionIsToldWhichOneTheHostHas)
    {
        TestSession session;
        std::unique_ptr<NetworkSystem> client = session.MakeSystem("0.9");
        client->Join(s_address, BinaryArchive());
        session.Step({ client.get() }, 0.5f);

        EXPECT_TRUE(PollAll(*session.m_host).empty());
        std::vector<NetEvent> const events = PollAll(*client);
        ASSERT_EQ(events.size(), 1u);
        EXPECT_EQ(events[0].m_type, NetEventType::Disconnected);
        EXPECT_EQ(events[0].m_reason, NetDisconnectReason::VersionMismatch);
        EXPECT_EQ(events[0].m_details, "The host has TestGame 1.0");
        EXPECT_EQ(client->GetRole(), NetRole::Offline);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, RefusedByTheGame)
    {
        TestSession session;
        std::unique_ptr<NetworkSystem> client = session.MakeSystem();
        client->Join(s_address, BinaryArchive());
        session.Step({ client.get() }, 0.5f);
        std::vector<NetEvent> const hostEvents = PollAll(*session.m_host);
        ASSERT_EQ(hostEvents.size(), 1u);
        session.m_host->RefuseJoin(hostEvents[0].m_connectionID, "Wrong code");
        session.Step({ client.get() }, 0.5f);

        std::vector<NetEvent> const events = PollAll(*client);
        ASSERT_EQ(events.size(), 1u);
        EXPECT_EQ(events[0].m_reason, NetDisconnectReason::Refused);
        EXPECT_EQ(events[0].m_details, "Wrong code");
        EXPECT_TRUE(PollAll(*session.m_host).empty()); // They were never a player, so nobody left
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, FullUntilSomeoneLeaves)
    {
        TestSession session;
        std::vector<std::unique_ptr<NetworkSystem>> clients;
        for (int i = 1; i <= 3; ++i)
        {
            clients.push_back(session.MakeSystem());
            EXPECT_EQ(session.JoinAndAccept(*clients.back()), i);
        }
        EXPECT_EQ(session.m_host->GetNumPlayers(), 4);

        std::unique_ptr<NetworkSystem> fifth = session.MakeSystem();
        fifth->Join(s_address, BinaryArchive());
        session.Step({ fifth.get() }, 0.5f);
        std::vector<NetEvent> hostEvents = PollAll(*session.m_host);
        ASSERT_EQ(hostEvents.size(), 1u);
        EXPECT_EQ(session.m_host->AcceptJoin(hostEvents[0].m_connectionID), s_invalidNetPlayerID);
        session.Step({ fifth.get() }, 0.5f);
        std::vector<NetEvent> const fifthEvents = PollAll(*fifth);
        ASSERT_EQ(fifthEvents.size(), 1u);
        EXPECT_EQ(fifthEvents[0].m_reason, NetDisconnectReason::SessionFull);

        // Player 2 leaves, and the next one gets their place
        clients[1]->Leave();
        session.Step({}, 0.5f);
        hostEvents = PollAll(*session.m_host);
        ASSERT_EQ(hostEvents.size(), 1u);
        EXPECT_EQ(hostEvents[0].m_type, NetEventType::PlayerLeft);
        EXPECT_EQ(hostEvents[0].m_playerID, 2);
        EXPECT_EQ(hostEvents[0].m_reason, NetDisconnectReason::Left);
        EXPECT_EQ(session.JoinAndAccept(*fifth), 2);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, EveryWayToLeave)
    {
        TestSession session;
        std::unique_ptr<NetworkSystem> client = session.MakeSystem();

        // Kicked, after a message that still arrives
        NetPlayerID playerID = session.JoinAndAccept(*client);
        session.m_host->SendToPlayer(playerID, s_testMessageType, MakeNumberMessage(5), NetDelivery::Reliable);
        session.m_host->KickPlayer(playerID, "Bye");
        session.Step({ client.get() }, 0.5f);
        std::vector<NetEvent> clientEvents = PollAll(*client);
        std::vector<NetEvent> hostEvents = PollAll(*session.m_host);
        ASSERT_EQ(clientEvents.size(), 2u);
        EXPECT_EQ(clientEvents[0].m_type, NetEventType::Message);
        EXPECT_EQ(clientEvents[1].m_reason, NetDisconnectReason::Kicked);
        EXPECT_EQ(clientEvents[1].m_details, "Bye");
        ASSERT_EQ(hostEvents.size(), 1u);
        EXPECT_EQ(hostEvents[0].m_reason, NetDisconnectReason::Kicked);

        // The connection breaks
        session.JoinAndAccept(*client);
        session.m_network.BreakAllConnections();
        session.Step({ client.get() }, 0.1f);
        clientEvents = PollAll(*client);
        hostEvents = PollAll(*session.m_host);
        ASSERT_EQ(clientEvents.size(), 1u);
        ASSERT_EQ(hostEvents.size(), 1u);
        EXPECT_EQ(clientEvents[0].m_reason, NetDisconnectReason::ConnectionLost);
        EXPECT_EQ(hostEvents[0].m_reason, NetDisconnectReason::ConnectionLost);

        // The host quits
        session.JoinAndAccept(*client);
        session.m_host->Leave();
        session.Step({ client.get() }, 0.5f);
        clientEvents = PollAll(*client);
        ASSERT_EQ(clientEvents.size(), 1u);
        EXPECT_EQ(clientEvents[0].m_reason, NetDisconnectReason::HostLeft);

        // Nobody is there anymore
        client->Join(s_address, BinaryArchive());
        session.Step({ client.get() }, 0.5f);
        clientEvents = PollAll(*client);
        ASSERT_EQ(clientEvents.size(), 1u);
        EXPECT_EQ(clientEvents[0].m_reason, NetDisconnectReason::CouldNotConnect);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, JoiningTimesOutWhenTheHostNeverAnswers)
    {
        TestSession session;
        std::unique_ptr<NetworkSystem> client = session.MakeSystem();
        client->Join(s_address, BinaryArchive());
        session.Step({ client.get() }, 6.f);

        std::vector<NetEvent> const events = PollAll(*client);
        ASSERT_EQ(events.size(), 1u);
        EXPECT_EQ(events[0].m_reason, NetDisconnectReason::JoinTimedOut);

        // Answering too late does nothing
        std::vector<NetEvent> const hostEvents = PollAll(*session.m_host);
        ASSERT_EQ(hostEvents.size(), 1u);
        EXPECT_EQ(session.m_host->AcceptJoin(hostEvents[0].m_connectionID), s_invalidNetPlayerID);
        EXPECT_EQ(session.m_host->GetNumPlayers(), 1);
    }



    //------------------------------------------------------------------------------------------------------------------
    // Someone who connects with their own program and sends whatever they like
    //
    TEST(NetworkSystem, NonsenseGetsDisconnected)
    {
        std::vector<std::vector<uint8_t>> const nonsense = {
            {},
            { 7 },
            { 7, 0, 1, 2, 3 },                                  // A game message without being a player
            { 250, 0 },                                         // An empty hello
            { 250, 0, 0, 0, 0, 0, 1, 2, 3, 4, 1, 0, 0, 0 },     // A hello with the wrong magic number
            { 250, 0, 1, 0, 0, 0, 1, 0, 0, 0, 'X' },            // A hello that brings a Name
            { 250, 9 },                                         // An unknown kind of delivery
            { 250, 2, 1 },                                      // Cut off in the middle of the number
            { 251, 0, 0, 0, 0, 0, 1 },                          // A welcome sent to the host
        };

        for (size_t i = 0; i < nonsense.size(); ++i)
        {
            TestSession session;
            SimulatedTransport stranger(session.m_network);
            NetConnectionID const connectionID = stranger.Connect(s_address);
            session.Step({}, 0.1f);
            stranger.Send(connectionID, nonsense[i], NetDelivery::Reliable);
            session.Step({}, 0.1f);

            NetTransportEvent event;
            ASSERT_TRUE(stranger.PollEvent(event));
            EXPECT_EQ(event.m_type, NetTransportEventType::Connected);
            ASSERT_TRUE(stranger.PollEvent(event)) << "Nonsense " << i;
            EXPECT_EQ(event.m_type, NetTransportEventType::Disconnected);
            EXPECT_EQ(event.m_reason, NetDisconnectReason::BadMessage);
            EXPECT_TRUE(PollAll(*session.m_host).empty());
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(NetworkSystem, TooBigToSend)
    {
        TestSession session;
        std::unique_ptr<NetworkSystem> client = session.MakeSystem();
        NetPlayerID const playerID = session.JoinAndAccept(*client);

        std::vector<uint8_t> bytes(s_maxNetMessageBytes);
        BinaryArchive tooBig;
        tooBig.Serialize(bytes);
        EXPECT_FALSE(session.m_host->SendToPlayer(playerID, s_testMessageType, tooBig, NetDelivery::Reliable));

        bytes.resize(s_maxNetMessageBytes - 100);
        BinaryArchive justFits;
        justFits.Serialize(bytes);
        EXPECT_TRUE(session.m_host->SendToPlayer(playerID, s_testMessageType, justFits, NetDelivery::Reliable));
        session.Step({ client.get() }, 0.1f);
        std::vector<NetEvent> const events = PollAll(*client);
        ASSERT_EQ(events.size(), 1u);
        EXPECT_EQ(events[0].m_bytes, justFits.GetBytes());
    }
}
