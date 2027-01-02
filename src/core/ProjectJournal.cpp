/*
 * ProjectJournal.cpp - implementation of ProjectJournal
 *
 * Copyright (c) 2006-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 *
 */

#include <cstdlib>
#include <QDomElement>

#include "ProjectJournal.h"
#include "Engine.h"
#include "JournallingObject.h"
#include "lmms_math.h"
#include "Song.h"
#include "AutomationClip.h"

namespace lmms
{

//! Avoid clashes between loaded IDs (have the bit cleared)
//! and newly created IDs (have the bit set)
static const int EO_ID_MSB = 1 << 23;

const int ProjectJournal::MAX_UNDO_STATES = 100; // TODO: make this configurable in settings

ProjectJournal::ProjectJournal() :
	m_joIDs(),
	m_undoCheckPoints(),
	m_redoCheckPoints(),
	m_journalling( false )
{
}




void ProjectJournal::undo()
{
	while( !m_undoCheckPoints.isEmpty() )
	{
		CheckPoint c = m_undoCheckPoints.pop();
		JournallingObject *jo = nullptr;
		{
			std::shared_lock lock{m_joIdMutex};
			jo = m_joIDs[c.joID];
		}

		if( jo )
		{
			DataFile curState( DataFile::Type::JournalData );
			jo->saveState( curState, curState.content() );
			m_redoCheckPoints.push( CheckPoint( c.joID, curState ) );

			bool prev = isJournalling();
			setJournalling( false );
			jo->restoreState( c.data.content().firstChildElement() );
			setJournalling( prev );
			Engine::getSong()->setModified();

			// loading AutomationClip connections correctly
			if (!c.data.content().elementsByTagName("automationclip").isEmpty())
			{
				AutomationClip::resolveAllIDs();
			}
			break;
		}
	}
}



void ProjectJournal::redo()
{
	while( !m_redoCheckPoints.isEmpty() )
	{
		CheckPoint c = m_redoCheckPoints.pop();
		JournallingObject *jo = nullptr;
		{
			std::shared_lock lock{m_joIdMutex};
			jo = m_joIDs[c.joID];
		}

		if( jo )
		{
			DataFile curState( DataFile::Type::JournalData );
			jo->saveState( curState, curState.content() );
			m_undoCheckPoints.push( CheckPoint( c.joID, curState ) );

			bool prev = isJournalling();
			setJournalling( false );
			jo->restoreState( c.data.content().firstChildElement() );
			setJournalling( prev );
			Engine::getSong()->setModified();
			break;
		}
	}
}

bool ProjectJournal::canUndo() const
{
	return !m_undoCheckPoints.isEmpty();
}

bool ProjectJournal::canRedo() const
{
	return !m_redoCheckPoints.isEmpty();
}



void ProjectJournal::addJournalCheckPoint( JournallingObject *jo )
{
	if( isJournalling() )
	{
		m_redoCheckPoints.clear();

		DataFile dataFile( DataFile::Type::JournalData );
		jo->saveState( dataFile, dataFile.content() );

		m_undoCheckPoints.push( CheckPoint( jo->id(), dataFile ) );
		if( m_undoCheckPoints.size() > MAX_UNDO_STATES )
		{
			m_undoCheckPoints.remove( 0, m_undoCheckPoints.size() - MAX_UNDO_STATES );
		}
	}
}


jo_id_t ProjectJournal::allocID(JournallingObject* obj)
{
	std::unique_lock lock{m_joIdMutex};
	jo_id_t id = locklessGenerateId();
	m_unregisteredIds.erase(id);
	m_joIDs[id] = obj;
	return id;
}

jo_id_t ProjectJournal::locklessGenerateId()
{
	jo_id_t id;
	for (jo_id_t tid = fastRand();
		m_joIDs.contains(id = tid % EO_ID_MSB | EO_ID_MSB) || m_unregisteredIds.contains(id);
		tid++) {}
	m_unregisteredIds.insert(id);
	return id;
}

jo_id_t ProjectJournal::generateId()
{
	std::unique_lock lock{m_joIdMutex};
	return locklessGenerateId();
}

void ProjectJournal::reallocID( const jo_id_t _id, JournallingObject * _obj )
{
	std::unique_lock lock{m_joIdMutex};
	//printf("realloc %d %d\n", _id, _obj );
//	if( m_joIDs.contains( _id ) )
	{
		m_unregisteredIds.erase(_id);
		m_joIDs[_id] = _obj;
	}
}




jo_id_t ProjectJournal::idToSave( jo_id_t id )
{
	return id & ~EO_ID_MSB;
}

jo_id_t ProjectJournal::idFromSave( jo_id_t id )
{
	return id | EO_ID_MSB;
}




void ProjectJournal::clearJournal()
{
	std::unique_lock lock{m_joIdMutex};
	m_undoCheckPoints.clear();
	m_redoCheckPoints.clear();

	for( JoIdMap::Iterator it = m_joIDs.begin(); it != m_joIDs.end(); )
	{
		if( it.value() == nullptr )
		{
			it = m_joIDs.erase( it );
		}
		else
		{
			++it;
		}
	}
}

void ProjectJournal::stopAllJournalling()
{
	std::shared_lock lock{m_joIdMutex};
	for( JoIdMap::Iterator it = m_joIDs.begin(); it != m_joIDs.end(); ++it)
	{
		if( it.value() != nullptr )
		{
			it.value()->setJournalling(false);
		}
	}
	setJournalling(false);
}

JournallingObject* ProjectJournal::journallingObject(const jo_id_t _id)
{
	std::shared_lock lock{m_joIdMutex};
	return m_joIDs.value(_id, nullptr);
}


JournallingObject* ProjectJournal::tryChangeID(JournallingObject* obj, const jo_id_t _id)
{
	std::unique_lock lock{m_joIdMutex};
	// m_joIDs[_id] may contain nullptr, don't return it in that case.
	if (const auto o = m_joIDs.value(_id, nullptr); o)
	{
		return o;
	}
	m_unregisteredIds.erase(obj->id());
	m_joIDs[obj->id()] = nullptr;

	m_unregisteredIds.erase(_id);
	m_joIDs[_id] = obj;
	return obj;
}



} // namespace lmms
