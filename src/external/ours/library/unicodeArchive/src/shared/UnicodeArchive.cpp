//======================================================================
//
// UnicodeArchive.cpp
// copyright (c) 2002 Sony Online Entertainment
//
//======================================================================

#include "unicodeArchive/FirstUnicodeArchive.h"
#include "unicodeArchive/UnicodeArchive.h"

#include "Archive/Archive.h"

//======================================================================

namespace Archive
{
	//-----------------------------------------------------------------------
	void get(ReadIterator & source, Unicode::String & target)
	{
		unsigned int size = 0;
		Archive::get (source, size);
		
		if (size > source.getSize() / sizeof (Unicode::unicode_char_t))
			throw ReadException("Archive::get(Unicode::String) - payload exceeds remaining buffer");

		// Copy the bytes: the packet data may not be aligned for unicode_char_t.
		target.resize (size);
		if (size)
			source.get (&target[0], size * static_cast<unsigned int>(sizeof (Unicode::unicode_char_t)));
	}
	
	//-----------------------------------------------------------------------
	
	void put(ByteStream & target, const Unicode::String & source)
	{
		const unsigned int size = static_cast<unsigned int>(source.size());
		Archive::put (target, size);
		target.put (source.data(), size * sizeof (Unicode::unicode_char_t));
	}
}
	
//======================================================================
