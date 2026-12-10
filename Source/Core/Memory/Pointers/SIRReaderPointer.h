/*
===========================================================================
SIREngine MPLv2 Source Code
Copyright (C) 2023-2027 Noah Van Til

This Source Code Form is subject to the terms of the Mozilla Public
License, v. 2.0. If a copy of the MPL was not distributed with this
file, You can obtain one at https://mozilla.org/MPL/2.0/.

This software is provided "as is", without warranty of any kind,
express or implied, including but not limited to the warranties
of merchantability, fitness for a particular purpose and noninfringement.
===========================================================================
*/

#ifndef __SIR_READER_POINTER_H__
#define __SIR_READER_POINTER_H__

#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
#pragma once
#endif

// Shared move-only ownership of an acquired reader record. Release remains
// specific to the publication protocol (hazard address or reader epoch).
template <typename T, typename Record, typename Policy>
class SIRReaderPointer
{
public:
	SIRReaderPointer( const SIRReaderPointer& ) = delete;
	SIRReaderPointer& operator=( const SIRReaderPointer& ) = delete;

	T *get() const noexcept
	{
		return m_pObject;
	}

	T *operator->() const noexcept
	{
		return m_pObject;
	}

	void reset() noexcept
	{
		if ( m_pRecord != nullptr ) {
			Policy::releaseRecord( m_pRecord );
		}
		m_pRecord = nullptr;
		m_pObject = nullptr;
	}

protected:
	Record *m_pRecord = nullptr;
	T *m_pObject = nullptr;

private:
	friend Policy;
	SIRReaderPointer() noexcept = default;

	~SIRReaderPointer() noexcept
	{
		reset();
	}

	SIRReaderPointer( SIRReaderPointer&& rOther ) noexcept
		: m_pRecord( rOther.m_pRecord ),
		  m_pObject( rOther.m_pObject )
	{
		rOther.m_pRecord = nullptr;
		rOther.m_pObject = nullptr;
	}

	SIRReaderPointer& operator=( SIRReaderPointer&& rOther ) noexcept
	{
		if ( this != &rOther ) {
			reset();
			m_pRecord = rOther.m_pRecord;
			m_pObject = rOther.m_pObject;
			rOther.m_pRecord = nullptr;
			rOther.m_pObject = nullptr;
		}
		return *this;
	}
};

#endif // __SIR_READER_POINTER_H__
