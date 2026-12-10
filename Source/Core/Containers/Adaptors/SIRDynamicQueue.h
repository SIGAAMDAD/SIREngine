// SPDX-License-Identifier: MPL-2.0
// Copyright (C) 2023-2027 Noah Van Til
#ifndef __SIR_DYNAMIC_QUEUE_H__
#define __SIR_DYNAMIC_QUEUE_H__
#include <Core/SIRPCH.h>
#ifdef SIR_PRAGMA_ONCE_SUPPORTED
	#pragma once
#endif
#include <Core/Containers/Sequences/SIRSegmentedDeque.h>
#include <Core/Algorithms/SIRAlgorithms.h>
// Growing FIFO. The original SIRQueue remains explicitly bounded.
template <typename T, typename Container = SIRSegmentedDeque<T>>
class SIRDynamicQueue
{
public:
	using value_type = T;
	using container_type = Container;
	using size_type = typename Container::size_type;
	explicit SIRDynamicQueue( const SIRContainerAllocator *pAllocator = getDefaultAllocator() ) noexcept : m_container( pAllocator ) {}
	explicit SIRDynamicQueue( Container&& rContainer ) noexcept : m_container( std::move( rContainer ) ) {}
	bool empty( void ) const noexcept { return m_container.empty(); }
	size_type size( void ) const noexcept { return m_container.size(); }
	T& front( void ) noexcept { return m_container.front(); }
	const T& front( void ) const noexcept { return m_container.front(); }
	T& back( void ) noexcept { return m_container.back(); }
	const T& back( void ) const noexcept { return m_container.back(); }
	bool push( const T& rValue ) { return m_container.push_back( rValue ); }
	bool push( T&& rValue ) { return m_container.push_back( std::move( rValue ) ); }
	template <typename... Args> bool emplace( Args&&... args ) { return m_container.emplace_back( std::forward<Args>( args )... ); }
	bool pop( void ) noexcept { return m_container.pop_front(); }
	void clear( void ) noexcept { m_container.clear(); }
	void swap( SIRDynamicQueue& rOther ) noexcept { m_container.swap( rOther.m_container ); }
	bool operator==( const SIRDynamicQueue& rOther ) const { return SIRAlgorithms::equal( m_container.begin(), m_container.end(), rOther.m_container.begin(), rOther.m_container.end() ); }
	bool operator!=( const SIRDynamicQueue& rOther ) const { return !( *this == rOther ); }
	bool operator<( const SIRDynamicQueue& rOther ) const { return SIRAlgorithms::lexicographical_compare( m_container.begin(), m_container.end(), rOther.m_container.begin(), rOther.m_container.end() ); }
	bool operator>( const SIRDynamicQueue& rOther ) const { return rOther < *this; }
	bool operator<=( const SIRDynamicQueue& rOther ) const { return !( rOther < *this ); }
	bool operator>=( const SIRDynamicQueue& rOther ) const { return !( *this < rOther ); }
private:
	Container m_container;
};
#endif // __SIR_DYNAMIC_QUEUE_H__
