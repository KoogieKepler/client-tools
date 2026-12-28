//======================================================================
//
// ChatRoomDataArchive.cpp
// copyright (c) 2002 Sony Online Entertainment
//
//======================================================================

#include "sharedNetworkMessages/FirstSharedNetworkMessages.h"
#include "unicodeArchive/UnicodeArchive.h"
#include "ChatLogEntryArchive.h"
#include "ChatLogEntry.h"
#include "sharedNetworkMessages/NetworkMessageTimestamp.h"

//----------------------------------------------------------------------
namespace Archive
{
	void get(ReadIterator& source, ChatLogEntry& target)
	{
		get(source, target.m_from);
		get(source, target.m_to);
		get(source, target.m_channel);
		get(source, target.m_message);
		// The wire carries signed 32-bit seconds; time_t is 64-bit on MSVC.
		int32_t wireTime = 0;
		get(source, wireTime);
		target.m_time = wireTime;
	}

	void put(ByteStream& target, const ChatLogEntry& source)
	{
		put(target, source.m_from);
		put(target, source.m_to);
		put(target, source.m_channel);
		put(target, source.m_message);
		put(target, NetworkMessageTimestamp::fromTime(source.m_time));
	}
}

//======================================================================
