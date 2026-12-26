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

#ifndef RUBIKS_OPTIMAL_H
#define RUBIKS_OPTIMAL_H

#include "common.h"
#include "cubie.h"
#include "pdb.h"
#include "search_ctl.h"

typedef struct
{
	const PatternDb * db;
	int max_depth;
	int threads;
	double time_limit_ms;
	int start_depth;
	int processes;
} OptimalParams;

typedef struct
{
	Move moves [MAX_SOLUTION];
	int len;
	bool found;
	int lower_bound;
	uint64_t nodes;
} OptimalResult;

int optimal_root_bound (const PatternDb * db , const Cubie * cube);

Result optimal_search (const Cubie * cube , const OptimalParams * params ,
SearchControl * ctl , OptimalResult * out);

#endif
