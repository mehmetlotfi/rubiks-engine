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

#ifndef RUBIKS_CLI_H
#define RUBIKS_CLI_H

#include "common.h"

typedef struct
{
	char port [8];
	char bind [128];
	int default_level;
	int http_threads;
	int solvers;
	int search_threads;
	int search_processes;
	double max_time_s;
	char cache_dir [512];
	bool no_tables;
	bool lazy_tables;
	bool build_tables;
	bool quiet;
	bool show_help;
	bool show_version;
} CliOptions;

Result cli_parse (int argc , char ** argv , CliOptions * out);

void cli_usage (const char * prog);

#endif
