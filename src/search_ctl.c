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

#include "search_ctl.h"
#include "time.h"

void search_ctl_init (SearchControl * c)
{
	atomic_init (&c -> cancel , false);
	atomic_init (&c -> best_len , -1);
	atomic_init (&c -> lower_bound , 0);
	atomic_init (&c -> nodes , 0);
	atomic_init (&c -> stage , STAGE_QUEUED);
}

double now_ms (void)
{
	struct timespec ts;
	clock_gettime (CLOCK_MONOTONIC , &ts);
	return (double) ts.tv_sec * 1000.0 + (double) ts.tv_nsec / 1e6;
}
