// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/EngineSubsystem.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/Name.h"
#include "EventCallbackFunction.h"
#include "EventSubscriber.h"
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>



struct EventSubscriber;
struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
// THE Event System
//
extern class EventSystem* g_eventSystem;



//----------------------------------------------------------------------------------------------------------------------
struct EventSystemConfig
{
    
};



//----------------------------------------------------------------------------------------------------------------------
// Event System
//
// Threading: Subscribe/Unsubscribe (and the const queries) are safe to call from any thread. The internal mutex is
// never held while a subscriber callback executes, so callbacks may freely subscribe, unsubscribe, or fire events.
//
// FireEvent runs against a snapshot of the subscriber list. If another thread unsubscribes mid-fire, the snapshot may
// still invoke that subscriber once, so the subscribed object must outlive any in-flight FireEvent calls.
//
class EventSystem : public EngineSubsystem
{
public:

    EventSystem(EventSystemConfig config);
    virtual ~EventSystem() override;

    virtual void Shutdown() override;

    // Returns the number of subscribers that responded to the FireEvent call
    int FireEvent(Name eventName) const;
    int FireEvent(Name eventName, NamedProperties& args) const;

    bool IsEventBound(Name eventName) const;
    bool IsFunctionBound(Name eventName, EventCallbackFunction callbackFunc) const;

    template<typename T_Object, typename T_Method>
    bool IsMethodBound(Name eventName, T_Object* object, T_Method method) const;

    void SubscribeFunction(Name eventName, EventCallbackFunction callbackFunc);
    void UnsubscribeFunction(Name eventName, EventCallbackFunction callbackFunc);

    template<typename T_Object, typename T_Method>
    void SubscribeMethod(Name eventName, T_Object* object, T_Method method);
     
    template<typename T_Object, typename T_Method>
    void UnsubscribeMethod(Name eventName, T_Object* object, T_Method method);

    Strings GetAllEventNames() const;

private:

    // Caller must already hold m_eventsMutex
    bool IsFunctionBoundUnsafe(Name eventName, EventCallbackFunction callbackFunc) const;

    template<typename T_Object, typename T_Method>
    bool IsMethodBoundUnsafe(Name eventName, T_Object* object, T_Method method) const;

protected:

    using SubscriberList = std::vector<std::shared_ptr<EventSubscriber>>;

    EventSystemConfig const m_config;

    // Guards m_events only. Never held while executing subscriber callbacks.
    mutable std::mutex m_eventsMutex;
    std::unordered_map<Name, SubscriberList> m_events;
};



//----------------------------------------------------------------------------------------------------------------------
template<typename T_Object, typename T_Method>
bool EventSystem::IsMethodBound(Name eventName, T_Object* object, T_Method method) const
{
    std::scoped_lock lock(m_eventsMutex);
    return IsMethodBoundUnsafe(eventName, object, method);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename T_Object, typename T_Method>
bool EventSystem::IsMethodBoundUnsafe(Name eventName, T_Object* object, T_Method method) const
{
    auto it = m_events.find(eventName);
    if (it == m_events.end())
    {
        return false;
    }

    SubscriberList const& subList = it->second;
    for (std::shared_ptr<EventSubscriber> const& sub : subList)
    {
        ASSERT_OR_DIE(sub != nullptr, "EventSystem::IsMethodBound() - EventSubscriber is null");
        if (sub->DoesObjectMatch(object) && sub->DoesFunctionMatch(&method))
        {
            return true;
        }
    }
    return false;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T_Object, typename T_Method>
void EventSystem::SubscribeMethod(Name eventName, T_Object* object, T_Method method)
{
    std::scoped_lock lock(m_eventsMutex);

    if (IsMethodBoundUnsafe(eventName, object, method))
    {
        ERROR_AND_DIE(StringUtils::StringF("EventSystem::SubscribeMethod() - Double binding to event '%s'", eventName.ToCStr()));
        return;
    }

    SubscriberList& subList = m_events[eventName];
    subList.emplace_back(std::make_shared<EventSubscriberMethod<T_Object>>(object, method));
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T_Object, typename T_Method>
void EventSystem::UnsubscribeMethod(Name eventName, T_Object* object, T_Method method)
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
        ASSERT_OR_DIE(sub != nullptr, "EventSystem::UnsubscribeMethod() - EventSubscriber is null");
        if (sub->DoesObjectMatch(object) && sub->DoesFunctionMatch(&method))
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
