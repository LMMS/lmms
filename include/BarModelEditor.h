// BarModelEditor.h — edit model values using a bar display
// Copyright © 2023 Michael Gregorius <michael.gregorius.git/at/arcor[dot]de> et al.
// License: GNU General Public License v2.0 or later
// See LICENSE.txt & doc/CONTRIBUTORS.

#pragma once

#ifndef LMMS_GUI_BAR_MODEL_EDITOR_H
#define LMMS_GUI_BAR_MODEL_EDITOR_H

#include "FloatModelEditorBase.h"


namespace lmms::gui
{

class LMMS_EXPORT BarModelEditor : public FloatModelEditorBase
{
	Q_OBJECT

public:
	Q_PROPERTY(QBrush backgroundBrush READ getBackgroundBrush WRITE setBackgroundBrush)
	Q_PROPERTY(QBrush barBrush READ getBarBrush WRITE setBarBrush)
	Q_PROPERTY(QColor textColor READ getTextColor WRITE setTextColor)

	BarModelEditor(QString text, FloatModel * floatModel, QWidget * parent = nullptr);

	void setPosition(const QPoint& p) override;

	// Define how the widget will behave in a layout
	QSizePolicy sizePolicy() const;

	QSize minimumSizeHint() const override;

	QSize sizeHint() const override;

	QBrush const & getBackgroundBrush() const;
	void setBackgroundBrush(QBrush const & backgroundBrush);

	QBrush const & getBarBrush() const;
	void setBarBrush(QBrush const & barBrush);

	QColor const & getTextColor() const;
	void setTextColor(QColor const & textColor);

	QRect valueRect() const;

protected:
	void paintEvent(QPaintEvent *event) override;

private:
	QString const m_text;

	QBrush m_backgroundBrush;
	QBrush m_barBrush;
	QColor m_textColor;
	const QMargins m_valueRectMargins = {3, 3, 3, 3};
};

} // namespace lmms::gui

#endif // LMMS_GUI_BAR_MODEL_EDITOR_H
