/*
 * BaseTextFloat.h - Base text float widget that is bound to 
 *                   its current screen
 *
 * Copyright (c) 2026 Joey Lintner <jlintgod/at/gmail.com>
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

#ifndef LMMS_GUI_BASE_TEXT_FLOAT_H
#define LMMS_GUI_BASE_TEXT_FLOAT_H

#include <QWidget>

#include "lmms_export.h"

namespace lmms::gui
{

class LMMS_EXPORT BaseTextFloat : public QWidget
{
	Q_OBJECT
public:
	BaseTextFloat();
	~BaseTextFloat() override = default;

	//! Positions the text float at @p w with an offset of @p offset.
	void moveGlobal(const QWidget* w, const QPoint& offset);
};

} // namespace lmms::gui


#endif // LMMS_GUI_BASE_TEXT_FLOAT_H