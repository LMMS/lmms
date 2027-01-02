/*
 * Effect.cpp - base-class for effects
 *
 * Copyright (c) 2006-2007 Danny McRae <khjklujn/at/users.sourceforge.net>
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

#include "Effect.h"

#include <QDomElement>

#include "AudioBuffer.h"
#include "ConfigManager.h"
#include "EffectChain.h"
#include "EffectControls.h"
#include "EffectView.h"
#include "SampleFrame.h"

namespace lmms
{


Effect::Effect(const Plugin::Descriptor* desc, Model* parent,
	const Descriptor::SubPluginFeatures::Key* key)
	: Plugin(desc, parent, key),
	m_parent( nullptr ),
	m_okay( true ),
	m_noRun( false ),
	m_awake(false),
	m_enabledModel( true, this, tr( "Effect enabled" ) ),
	m_wetDryModel( 1.0f, -1.0f, 1.0f, 0.01f, this, tr( "Wet/Dry mix" ) ),
	m_autoQuitModel( 1.0f, 1.0f, 8000.0f, 100.0f, 1.0f, this, tr( "Decay" ) ),
	m_autoQuitEnabled(ConfigManager::inst()->value("ui", "disableautoquit", "1").toInt() == 0)
{
	m_wetDryModel.setCenterValue(0);

	// Call the virtual method onEnabledChanged so that effects can react to changes,
	// e.g. by resetting state.
	connect(&m_enabledModel, &BoolModel::dataChanged, [this] { onEnabledChanged(); });
}

void Effect::saveSettings(QDomDocument& doc, QDomElement& elem)
{
	m_enabledModel.saveSettings(doc, elem, "on");
	m_wetDryModel.saveSettings(doc, elem, "wet");
	m_autoQuitModel.saveSettings(doc, elem, "autoquit");
	controls()->saveState(doc, elem);
}




void Effect::loadSettings(const QDomElement& elem)
{
	m_enabledModel.loadSettings(elem, "on");
	m_wetDryModel.loadSettings(elem, "wet");
	m_autoQuitModel.loadSettings(elem, "autoquit");

	QDomNode node = elem.firstChild();
	while( !node.isNull() )
	{
		if( node.isElement() )
		{
			if( controls()->nodeName() == node.nodeName() )
			{
				controls()->restoreState( node.toElement() );
			}
		}
		node = node.nextSibling();
	}
}




bool Effect::processAudioBuffer(AudioBuffer& inOut)
{
	if (!isAwake())
	{
		if (!inOut.hasSignal(0b11))
		{
			// Sleeping plugins need to zero any track channels their output is routed to in order to
			// prevent sudden track channel passthrough behavior when the plugin is put to sleep.
			// Otherwise auto-quit could become audibly noticeable, which is not intended.

			inOut.silenceChannels(0b11);

			return false;
		}

		wakeUp();
	}

	if (!isProcessingAudio())
	{
		// Plugin is awake but not processing audio
		processBypassedImpl();
		return false;
	}

	const auto status = processImpl(inOut.interleavedBuffer().asSampleFrames().data(), inOut.frames());

	// Copy interleaved plugin output to planar
	toPlanar(inOut.interleavedBuffer(), inOut.groupBuffers(0));

	const auto sanitized = Engine::audioEngine()->sanitizationEnabled() ? inOut.sanitize(0b11) : false;
	m_corrupted.store(sanitized, std::memory_order_relaxed);

	// Update silence status for track channels the processor wrote to
	const bool silentOutput = inOut.updateSilenceFlags(0b11);

	switch (status)
	{
		case ProcessStatus::Continue:
			break;
		case ProcessStatus::ContinueIfNotQuiet:
			handleAutoQuit(silentOutput);
			break;
		case ProcessStatus::Sleep:
			goToSleep();
			return false;
		default:
			break;
	}

	return isAwake();
}



Effect* Effect::instantiate(const QString& pluginName,
	Model* parent,
	Descriptor::SubPluginFeatures::Key* key)
{
	Plugin* p = Plugin::instantiateWithKey(pluginName, parent, key);
	// check whether instantiated plugin is an effect
	if (dynamic_cast<Effect*>(p) != nullptr)
	{
		// everything ok, so return pointer
		auto effect = dynamic_cast<Effect*>(p);
		effect->m_parent = dynamic_cast<EffectChain*>(parent);
		return effect;
	}

	// not quite... so delete plugin and leave it up to the caller to instantiate a DummyEffect
	delete p;

	return nullptr;
}



QDomElement Effect::savePresetState(QDomDocument& doc, QDomElement& parent)
{
	QDomElement effectElement = saveState(doc, parent);

	// These attributes are added to ensure proper preset are applied to proper effects
	effectElement.setAttribute("pluginname", QString::fromUtf8(descriptor()->name));
	effectElement.setAttribute("displayname", displayName());

	// Set every guivisible in vsteffectcontrols to 1.
	// This exists because of that Show/Hide button.
	// This just draws every VST's GUI as if Show is active.
	const auto vstControls = effectElement.elementsByTagName("vsteffectcontrols");
	for (int i = 0; i < vstControls.size(); ++i)
	{
		vstControls.at(i).toElement().setAttribute("guivisible", 1);
	}

	effectElement.appendChild(key().saveXML(doc));
	return effectElement;
}



Effect::PresetLoadResult Effect::restorePresetState(const QDomElement& thisElement)
{
	if (thisElement.isNull())
	{
		return Effect::PresetLoadResult::CouldntRead;
	}

	auto effectElement = thisElement.firstChildElement("effect");

	// Single-effect presets store the settings directly in the root element
	if (effectElement.isNull() && !thisElement.attribute("pluginname").isEmpty())
	{
		effectElement = thisElement;
	}

	if (effectElement.isNull())
	{
		return Effect::PresetLoadResult::NoEffectInFile;
	}

	const auto displayName = effectElement.attribute("displayname");
	const auto pluginName = effectElement.attribute("pluginname");

	if (this->descriptor() == nullptr
		|| (!displayName.isEmpty() && displayName != this->displayName())
		|| pluginName != QString::fromUtf8(this->descriptor()->name))
	{
		return Effect::PresetLoadResult::CouldntApply;
	}

	// Same logic is in Effect::savePresetState.
	// The reason it's added in this preset loading function as well is
	// in case the user changed it manually after saving (it should always be 1).
	const auto vstControls = effectElement.elementsByTagName("vsteffectcontrols");
	for (int i = 0; i < vstControls.size(); ++i)
	{
		vstControls.at(i).toElement().setAttribute("guivisible", 1);
	}

	restoreState(effectElement);

	return Effect::PresetLoadResult::Success;
}



Effect* Effect::createFromPresetState(
	const QDomElement& effectElement,
	EffectChain* parent)
{
	auto pluginName = effectElement.attribute("pluginname");

	if (pluginName.isEmpty())
	{
		return nullptr;
	}

	const auto keyElement = effectElement.firstChildElement("key");
	EffectKey key(keyElement);

	auto effect = instantiate(pluginName, parent, &key);
	if (effect == nullptr || !effect->isOkay())
	{
		delete effect;
		return nullptr;
	}

	auto plr = effect->restorePresetState(effectElement);
	return (plr == Effect::PresetLoadResult::Success) ? effect : nullptr;
}



void Effect::handleAutoQuit(bool silentOutput)
{
	if (!m_autoQuitEnabled)
	{
		return;
	}

	// Check whether we need to continue processing input. Restart the
	// counter if the threshold has been exceeded.

	if (silentOutput)
	{
		// The output buffer is quiet, so check if auto-quit should be activated yet
		if (++m_quietBufferCount > timeout())
		{
			// Activate auto-quit
			goToSleep();
		}
	}
	else
	{
		// The output buffer is not quiet
		m_quietBufferCount = 0;
	}
}




gui::PluginView * Effect::instantiateView( QWidget * _parent )
{
	return new gui::EffectView( this, _parent );
}

} // namespace lmms
