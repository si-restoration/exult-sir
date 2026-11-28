/*
 *  Copyright (C) 2026  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 */
#ifndef SOUND_CATEGORIES_H
#define SOUND_CATEGORIES_H
#include "sound_map.h"
/*
 *  Volume categories for sound effects (docs/sound_map.md, "Volume categories").
 *  The category list, the default category of every event and site, and the
 *  percent range are tables in sound_categories.cc. This file includes no
 *  engine headers, so it can be tested alone.
 */
// The category of a sound: ctx.category when the hook set one, else the table.
Sfx_category category_of(const Sfx_ctx& ctx);
// The table only (event, and for Engine sounds the site).
Sfx_category default_category_of(const Sfx_ctx& ctx);
// Player volume of a category, 0-100. Starts at 100.
int  category_percent(Sfx_category cat);
void set_category_percent(Sfx_category cat, int percent);    // clamped to 0-100
void reset_category_percents();                              // all 100
// The name used in exult.cfg (config/audio/categories/<name>) and in rules (category=<name>).
const char* category_name(Sfx_category cat);
// -1 when name is not a category.
int category_from_name(const char* name);
#endif
