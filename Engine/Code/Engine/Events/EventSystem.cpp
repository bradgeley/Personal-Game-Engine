// Bradley Christensen - 2022-2026
#include "Engine/Events/EventSystem.h"
#include "EventSubscriber.h"
#include "Engine/Core/NamedProperties.h"



//----------------------------------------------------------------------------------------------------------------------
EventSystem* g_eventSystem = nullptr;



//----------------------------------------------------------------------------------------------------------------------
EventSystem::EventSystem(EventSystemConfig config) : EngineSubsystem("EventSystem"), m_config(config)
{
}



//----------------------------------------------------------------------------------------------------------------------
EventSystem::~EventSystem()
{
	g_eventSystem = nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
void EventSystem::Shutdown()
{
    std::scoped_lock lock(m_eventsMutex);

    // Subscribers are shared_ptrs, so they are freed when the last reference (including any in-flight FireEvent
    // snapshot) goes away
    m_events.clear();
}



//----------------------------------------------------------------------------------------------------------------------
int EventSystem::FireEvent(Name eventName) const
{
    NamedProperties emptyArgs;
    return FireEvent(eventName, emptyArgs);
}



//----------------------------------------------------------------------------------------------------------------------
int EventSystem::FireEvent(Name eventName, NamedProperties& args) const
{
    // Snapshot under the lock, execute without it. Holding shared_ptrs keeps each subscriber alive for the duration
    // of the call, even if another thread (or the callback itself) unsubscribes it.
    SubscriberList snapshot;
    {
        std::scoped_lock lock(m_eventsMutex);

        auto it = m_events.find(eventName);
        if (it == m_events.end())
        {
            return 0;
        }
        snapshot = it->second;
    }

    int numExecuted = 0;
    for (std::shared_ptr<EventSubscriber> const& sub : snapshot)
    {
        ASSERT_OR_DIE(sub != nullptr, "EventSystem::FireEvent() - EventSubscriber is null");
        bool consumed = sub->Execute(args);
        numExecuted++;
        if (consumed) 
        {
            break;
        }
    }

    return numExecuted;
}



//----------------------------------------------------------------------------------------------------------------------
bool EventSystem::IsEventBound(Name eventName) const
{
    std::scoped_lock lock(m_eventsMutex);

    auto it = m_events.find(eventName);
    if (it == m_events.end())
    {
        return false;
    }

    SubscriberList const& subList = it->second;
    return !subList.empty();
}



//----------------------------------------------------------------------------------------------------------------------
bool EventSystem::IsFunctionBound(Name eventName, EventCallbackFunction callbackFunc) const
{
    std::scoped_lock lock(m_eventsMutex);
    return IsFunctionBoundUnsafe(eventName, callbackFunc);
}



//----------------------------------------------------------------------------------------------------------------------
bool EventSystem::IsFunctionBoundUnsafe(Name eventName, EventCallbackFunction callbackFunc) const
{
    auto it = m_events.find(eventName);
    if (it == m_events.end())
    {
        return false;
    }

    SubscriberList const& subList = it->second;
    for (std::shared_ptr<EventSubscriber> const& sub : subList)
    {
        ASSERT_OR_DIE(sub != nullptr, "EventSystem::IsFunctionBound() - EventSubscriber is null");
        // Check "no object" first: a method subscriber would read the function pointer as a member function pointer
        if (sub->DoesObjectMatch(nullptr) && sub->DoesFunctionMatch((void const*) callbackFunc))
        {
            return true;
        }
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
void EventSystem::SubscribeFunction(Name eventName, EventCallbackFunction callbackFunc)
{
    std::scoped_lock lock(m_eventsMutex);

    if (IsFunctionBoundUnsafe(eventName, callbackFunc))
    {
        ERROR_AND_DIE(StringUtils::StringF("EventSystem::SubscribeFunction() - Double binding to event '%s'", eventName.ToCStr()));
        return;
    }

    SubscriberList& subList = m_events[eventName];
    subList.emplace_back(std::make_shared<EventSubscriberFunction>(callbackFunc));
}



//----------------------------------------------------------------------------------------------------------------------
void EventSystem::UnsubscribeFunction(Name eventName, EventCallbackFunction callbackFunc)
{
    std::scoped_lock lock(m_eventsMutex);

    auto eventIt = m_events.find(eventName);
    if (eventIt == m_events.end())
    {
        return;
    }

    SubscriberList& subList = eventIt->second;
    for (auto subIt = subList.begin(); subIt != subList.end();)
    {
        std::shared_ptr<EventSubscriber> const& sub = *subIt;
        ASSERT_OR_DIE(sub != nullptr, "EventSystem::UnsubscribeFunction() - EventSubscriber is null");
        if (sub->DoesObjectMatch(nullptr) && sub->DoesFunctionMatch((void const*) callbackFunc))
        {
            subIt = subList.erase(subIt);
        }
        else
        {
            ++subIt;
        }
    }

    if (subList.empty())
    {
        m_events.erase(eventIt);
    }
}



//----------------------------------------------------------------------------------------------------------------------
Strings EventSystem::GetAllEventNames() const
{
    std::scoped_lock lock(m_eventsMutex);

    Strings result;
    result.reserve(m_events.size());
    for (auto const& pair : m_events)
    {
        result.emplace_back(pair.first.ToString());
    }
    return result;
}
