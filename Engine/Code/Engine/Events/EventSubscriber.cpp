// Bradley Christensen - 2022-2026
#include "Engine/Events/EventSubscriber.h"
#include <cstddef>



//----------------------------------------------------------------------------------------------------------------------
EventSubscriberFunction::EventSubscriberFunction(EventCallbackFunction f) : m_callbackFunc(f)
{
    
}



//----------------------------------------------------------------------------------------------------------------------
bool EventSubscriberFunction::DoesObjectMatch(void const* objectAddress) const
{
    // A plain function has no object, so it matches "no object". Callers look up function subscribers with
    // DoesObjectMatch(nullptr), which used to always fail, so delegates could never find or unsubscribe them.
    return objectAddress == nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
bool EventSubscriberFunction::DoesFunctionMatch(void const* functionAddress) const
{
    return *reinterpret_cast<size_t const*>(&m_callbackFunc) == *reinterpret_cast<size_t const*>(&functionAddress);
}



//----------------------------------------------------------------------------------------------------------------------
bool EventSubscriberFunction::Execute(NamedProperties& args)
{
    return m_callbackFunc(args);
}
