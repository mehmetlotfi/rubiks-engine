/*
 *  rubiks-engine - A standalone Rubik’s Cube solving engine that provides a simple API for external applications to solve 3×3×3 cubes.
 *
 *  Copyright (C) 2026  Mehmet Lotfi
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef RUBIKS_SEARCH_CTL_H
#define RUBIKS_SEARCH_CTL_H

#include "common.h"
#include "stdatomic.h"

typedef struct
{
	atomic_bool cancel;
	atomic_int best_len;
	atomic_int lower_bound;
	atomic_ullong nodes;
	atomic_int stage;
} SearchControl;

typedef enum
{
	STAGE_QUEUED = 0 ,
	STAGE_PROBE ,
	STAGE_LBL ,
	STAGE_TWOPHASE ,
	STAGE_TABLES ,
	STAGE_OPTIMAL ,
	STAGE_FINISHED
} SearchStage;

void search_ctl_init (SearchControl * c);

double now_ms (void);

#endif
