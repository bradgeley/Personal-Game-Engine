// Bradley Christensen - 2022-2026
#include "Engine/Events/EventDelegate.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
EventDelegate::~EventDelegate()
{
	for (EventSubscriber*& sub : m_subs)
	{
		delete sub;
		sub = nullptr;
	}
	m_subs.clear();

	for (EventSubscriber*& sub : m_pendingDeletes)
	{
		delete sub;
		sub = nullptr;
	}
	m_pendingDeletes.clear();
}



//----------------------------------------------------------------------------------------------------------------------
int EventDelegate::Broadcast(NamedProperties& args) const
{
	// Run a snapshot, so a callback that subscribes or unsubscribes on this delegate doesn't invalidate the loop.
	// Subscribers added during the broadcast first run on the next one; ones removed during it are skipped.
	std::vector<EventSubscriber*> const subs = m_subs;
	++m_broadcastDepth;

	int numExecuted = 0;
	for (EventSubscriber* sub : subs)
	{
		ASSERT_OR_DIE(sub != nullptr, "EventDelegate::Broadcast() - EventSubscriber is null");
		if (IsPendingDelete(sub))
		{
			continue;
		}

		bool consumed = sub->Execute(args);
		numExecuted++;
		if (consumed)
		{
			break;
		}
	}

	--m_broadcastDepth;
	if (m_broadcastDepth == 0)
	{
		for (EventSubscriber* sub : m_pendingDeletes)
		{
			delete sub;
		}
		m_pendingDeletes.clear();
	}
	return numExecuted;
}



//----------------------------------------------------------------------------------------------------------------------
void EventDelegate::SubscribeFunction(EventCallbackFunction callbackFunc)
{
    m_subs.emplace_back(new EventSubscriberFunction(callbackFunc));
}



//----------------------------------------------------------------------------------------------------------------------
void EventDelegate::UnsubscribeFunction(EventCallbackFunction callbackFunc)
{
	for (auto it = m_subs.begin(); it != m_subs.end(); it++)
	{
		EventSubscriber* sub = *it;
		ASSERT_OR_DIE(sub != nullptr, "EventDelegate::UnsubscribeFunction() - EventSubscriber is null");
		if (sub->DoesObjectMatch(nullptr) && sub->DoesFunctionMatch((void const*)callbackFunc))
		{
			RemoveSubscriber(it);
			return;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool EventDelegate::IsFunctionBound(EventCallbackFunction callbackFunc) const
{
	for (EventSubscriber* const& sub : m_subs)
	{
		ASSERT_OR_DIE(sub != nullptr, "EventDelegate::IsFunctionBound() - EventSubscriber is null");
		if (sub->DoesObjectMatch(nullptr) && sub->DoesFunctionMatch((void const*) callbackFunc))
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
void EventDelegate::RemoveSubscriber(std::vector<EventSubscriber*>::iterator it)
{
	EventSubscriber* sub = *it;
	m_subs.erase(it);

	if (m_broadcastDepth > 0)
	{
		m_pendingDeletes.push_back(sub);
	}
	else
	{
		delete sub;
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool EventDelegate::IsPendingDelete(EventSubscriber const* sub) const
{
	return std::find(m_pendingDeletes.begin(), m_pendingDeletes.end(), sub) != m_pendingDeletes.end();
}
