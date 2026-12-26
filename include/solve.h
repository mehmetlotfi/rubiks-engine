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

#ifndef RUBIKS_SOLVE_H
#define RUBIKS_SOLVE_H

#include "common.h"
#include "cubie.h"
#include "search_ctl.h"
#include "tablestore.h"

#define LEVEL_MIN 1
#define LEVEL_MAX 4

typedef struct
{
	int level;
	double time_limit_ms;
	int threads;
	TableStore * store;
	int processes;
} SolveOptions;

typedef struct
{
	Move moves [MAX_RESULT_MOVES];
	int len;
	bool optimal;
	int lower_bound;
	char algorithm [48];
	bool timed_out;
	bool tables_missing;
	int level;
	double elapsed_ms;
	uint64_t nodes;
} SolveResult;

const char * level_name (int level);
const char * level_description (int level);
double level_default_time_ms (int level);

double level_blend (int level);

Result solve_cube (const Cubie * cube , const SolveOptions * opt ,
SearchControl * ctl , SolveResult * res);

#endif
