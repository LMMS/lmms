// SendButtonIndicator.h
// Copyright © 2014 Tobias Junghans <tobydox/at/veyon/dot/io> et al.
// License: GNU General Public License v2.0 or later
// See LICENSE.txt & doc/CONTRIBUTORS.

#ifndef LMMS_GUI_SEND_BUTTON_INDICATOR_H
#define LMMS_GUI_SEND_BUTTON_INDICATOR_H

#include <QLabel>
#include "embed.h"


namespace lmms
{

class FloatModel;

namespace gui
{

class MixerChannelView;
class MixerView;

class SendButtonIndicator : public QLabel
{
public:
	SendButtonIndicator(QWidget* parent, MixerChannelView* owner, MixerView* mv);

	void mousePressEvent(QMouseEvent* e) override;
	void updateLightStatus();

private:

	MixerChannelView* m_parent;
	MixerView* m_mv;
	QPixmap m_qpmOff = embed::getIconPixmap("mixer_send_off", 29, 20);
	QPixmap m_qpmOn = embed::getIconPixmap("mixer_send_on", 29, 20);

	FloatModel* getSendModel();
};


} // namespace gui

} // namespace lmms

#endif // LMMS_GUI_SEND_BUTTON_INDICATOR_H
