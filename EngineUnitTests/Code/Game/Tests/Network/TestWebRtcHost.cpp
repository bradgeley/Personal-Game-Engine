// Bradley Christensen - 2022-2026
#include "pch.h"
#include "Engine/Network/WebRtcHost.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include "Engine/Network/WebRtcMessages.h"
#pragma warning(push, 0)
#include <rtc/rtc.hpp>
#pragma warning(pop)
#include <gtest/gtest.h>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// WebRtcHost Unit Tests. These are real connections, from this PC to itself, with the library in place of a browser.
//
namespace TestWebRtcHost
{
    constexpr int s_stepMilliseconds = 5;
    constexpr float s_maxWaitSeconds = 12.f;
    constexpr uint32_t s_friendNumber = 77;
    constexpr NetConnectionID s_connectionID = 5;



    //------------------------------------------------------------------------------------------------------------------
    struct TestBrowser
    {
        std::shared_ptr<rtc::PeerConnection> m_peer;
        std::shared_ptr<rtc::DataChannel> m_reliableChannel;
        std::shared_ptr<rtc::DataChannel> m_unreliableChannel;
        std::mutex m_mutex;
        std::vector<std::vector<uint8_t>> m_messages; // Put back together
        std::vector<uint8_t> m_unfinishedMessage;
    };



    //------------------------------------------------------------------------------------------------------------------
    static void SendFromBrowser(rtc::DataChannel& channel, std::vector<uint8_t> const& bytes)
    {
        channel.send(reinterpret_cast<rtc::byte const*>(bytes.data()), bytes.size());
    }



    //------------------------------------------------------------------------------------------------------------------
    static void ReceivePart(TestBrowser& browser, rtc::binary const& bytes)
    {
        std::lock_guard<std::mutex> lock(browser.m_mutex);
        std::vector<uint8_t> part(bytes.size());
        memcpy(part.data(), bytes.data(), bytes.size());
        bool isFinished = false;
        EXPECT_TRUE(WebRtcMessages::AddPart(browser.m_unfinishedMessage, part, isFinished));
        if (isFinished)
        {
            browser.m_messages.push_back(browser.m_unfinishedMessage);
            browser.m_unfinishedMessage.clear();
        }
    }



    //------------------------------------------------------------------------------------------------------------------
    static size_t GetNumMessages(TestBrowser& browser)
    {
        std::lock_guard<std::mutex> lock(browser.m_mutex);
        return browser.m_messages.size();
    }



    //------------------------------------------------------------------------------------------------------------------
    static bool HasWaitedTooLong(std::chrono::steady_clock::time_point start)
    {
        std::chrono::duration<float> const waited = std::chrono::steady_clock::now() - start;
        return waited.count() > s_maxWaitSeconds;
    }



    //------------------------------------------------------------------------------------------------------------------
    static void Step(WebRtcHost& host)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(s_stepMilliseconds));
        host.Update(s_stepMilliseconds * 0.001f);
    }



    //------------------------------------------------------------------------------------------------------------------
    static bool WaitForEvent(WebRtcHost& host, NetTransportEvent& out_event)
    {
        std::chrono::steady_clock::time_point const start = std::chrono::steady_clock::now();
        while (!host.PollEvent(out_event))
        {
            if (HasWaitedTooLong(start))
            {
                return false;
            }
            Step(host);
        }
        return true;
    }



    //------------------------------------------------------------------------------------------------------------------
    static bool WaitForMessages(WebRtcHost& host, TestBrowser& browser, size_t numMessages)
    {
        std::chrono::steady_clock::time_point const start = std::chrono::steady_clock::now();
        while (GetNumMessages(browser) < numMessages)
        {
            if (HasWaitedTooLong(start))
            {
                return false;
            }
            Step(host);
        }
        return true;
    }



    //------------------------------------------------------------------------------------------------------------------
    static bool Connect(WebRtcHost& host, TestBrowser& browser)
    {
        rtc::Configuration config;
        config.disableAutoNegotiation = true;
        browser.m_peer = std::make_shared<rtc::PeerConnection>(config);
        rtc::DataChannelInit options;
        options.negotiated = true;
        options.id = WebRtcMessages::s_reliableChannel;
        browser.m_reliableChannel = browser.m_peer->createDataChannel("reliable", options);
        options.id = WebRtcMessages::s_unreliableChannel;
        options.reliability.unordered = true;
        options.reliability.maxRetransmits = 0;
        browser.m_unreliableChannel = browser.m_peer->createDataChannel("unreliable", options);
        TestBrowser* browserPointer = &browser;
        browser.m_reliableChannel->onMessage([browserPointer](rtc::binary bytes) { ReceivePart(*browserPointer, bytes); }, nullptr);
        browser.m_peer->setLocalDescription(rtc::Description::Type::Offer);

        std::chrono::steady_clock::time_point const start = std::chrono::steady_clock::now();
        while (browser.m_peer->gatheringState() != rtc::PeerConnection::GatheringState::Complete)
        {
            if (HasWaitedTooLong(start))
            {
                return false;
            }
            Step(host);
        }
        std::string const offer = WebRtcMessages::s_signalStart + std::string(*browser.m_peer->localDescription());
        host.HandleOffer(s_friendNumber, std::vector<uint8_t>(offer.begin(), offer.end()), s_connectionID);

        JoinServerMessage answer;
        while (!host.PollAnswer(answer))
        {
            if (HasWaitedTooLong(start))
            {
                return false;
            }
            Step(host);
        }
        EXPECT_EQ(answer.m_friendNumber, s_friendNumber);
        std::string const answerText(answer.m_bytes.begin() + strlen(WebRtcMessages::s_signalStart), answer.m_bytes.end());
        browser.m_peer->setRemoteDescription(rtc::Description(answerText, rtc::Description::Type::Answer));

        NetTransportEvent event;
        return WaitForEvent(host, event) && event.m_type == NetTransportEventType::Connected && event.m_connectionID == s_connectionID;
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(WebRtcHost, SendBothWaysAndDisconnect)
    {
        TestBrowser browser; // Outlives the host's side
        WebRtcHost host;
        ASSERT_TRUE(Connect(host, browser));

        // The biggest message each way, in parts
        std::vector<uint8_t> bigMessage(s_maxNetMessageBytes, 42);
        bigMessage[100000] = 7;
        host.Send(s_connectionID, bigMessage, NetDelivery::Reliable);
        ASSERT_TRUE(WaitForMessages(host, browser, 1));
        EXPECT_EQ(browser.m_messages[0], bigMessage);
        for (std::vector<uint8_t> const& part : WebRtcMessages::Split(bigMessage))
        {
            SendFromBrowser(*browser.m_reliableChannel, part);
        }
        NetTransportEvent event;
        ASSERT_TRUE(WaitForEvent(host, event));
        EXPECT_EQ(event.m_type, NetTransportEventType::Message);
        EXPECT_EQ(event.m_bytes, bigMessage);

        SendFromBrowser(*browser.m_unreliableChannel, { 1, 2, 3 });
        ASSERT_TRUE(WaitForEvent(host, event));
        EXPECT_EQ(event.m_bytes, std::vector<uint8_t>({ 1, 2, 3 }));

        // What was sent right before disconnecting still arrives, and then the reason
        host.Send(s_connectionID, bigMessage, NetDelivery::Reliable);
        host.Disconnect(s_connectionID, NetDisconnectReason::Kicked, "Bye");
        EXPECT_FALSE(host.HasConnection(s_connectionID));
        ASSERT_TRUE(WaitForMessages(host, browser, 3));
        EXPECT_EQ(browser.m_messages[1], bigMessage);
        NetDisconnectReason reason = NetDisconnectReason::Unknown;
        std::string details;
        ASSERT_TRUE(WebRtcMessages::IsGoodbye(browser.m_messages[2]));
        WebRtcMessages::ReadGoodbye(browser.m_messages[2], reason, details);
        EXPECT_EQ(reason, NetDisconnectReason::Kicked);
        EXPECT_EQ(details, "Bye");
        browser.m_peer->close();
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(WebRtcHost, BrowserLeaves)
    {
        TestBrowser browser;
        WebRtcHost host;
        ASSERT_TRUE(Connect(host, browser));
        browser.m_peer->close(); // Like closing the page
        NetTransportEvent event;
        ASSERT_TRUE(WaitForEvent(host, event));
        EXPECT_EQ(event.m_type, NetTransportEventType::Disconnected);
        EXPECT_EQ(event.m_reason, NetDisconnectReason::ConnectionLost);
        EXPECT_FALSE(host.HasConnection(s_connectionID));
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(WebRtcHost, NonsenseOffers)
    {
        WebRtcHost host;
        for (std::string const text : { "", "WRTC", "WRTCnonsense", "WRTCv=0\r\nm=application 9 UDP/DTLS/SCTP webrtc-datachannel\r\n", "hello" })
        {
            host.HandleOffer(s_friendNumber, std::vector<uint8_t>(text.begin(), text.end()), s_connectionID);
            EXPECT_FALSE(host.HasConnection(s_connectionID)) << text;
        }
        Step(host);
    }



    //------------------------------------------------------------------------------------------------------------------
    TEST(WebRtcMessages, SplitAndAddParts)
    {
        for (size_t const numBytes : { size_t(0), size_t(1), WebRtcMessages::s_maxPartBytes - 1, WebRtcMessages::s_maxPartBytes, WebRtcMessages::s_maxPartBytes * 3 })
        {
            std::vector<uint8_t> const message(numBytes, 9);
            std::vector<uint8_t> result;
            bool isFinished = false;
            for (std::vector<uint8_t> const& part : WebRtcMessages::Split(message))
            {
                EXPECT_FALSE(isFinished);
                EXPECT_LE(part.size(), WebRtcMessages::s_maxPartBytes);
                EXPECT_TRUE(WebRtcMessages::AddPart(result, part, isFinished));
            }
            EXPECT_TRUE(isFinished);
            EXPECT_EQ(result, message);
        }

        std::vector<uint8_t> unfinishedMessage(s_maxNetMessageBytes + WebRtcMessages::s_maxPartBytes, 1);
        bool isFinished = false;
        EXPECT_FALSE(WebRtcMessages::AddPart(unfinishedMessage, { 0, 1 }, isFinished));
        EXPECT_FALSE(WebRtcMessages::AddPart(unfinishedMessage, {}, isFinished));
    }
}



#endif // NETWORK_USE_STEAM_SOCKETS
