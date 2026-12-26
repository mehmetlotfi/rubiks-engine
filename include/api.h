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

#ifndef RUBIKS_API_H
#define RUBIKS_API_H

#include "common.h"
#include "http.h"
#include "jobs.h"
#include "tablestore.h"

typedef struct
{
	JobStore * jobs;
	TableStore * tables;
	int default_level;
	double started_ms;
	int port;
} ApiContext;

void api_handle (const HttpRequest * req , HttpResponse * res , void * ctx);

typedef struct
{
	const char * method;
	const char * pattern;
	const char * summary;
} ApiRoute;

extern const ApiRoute API_ROUTES [];
extern const size_t API_ROUTE_COUNT;

#endif
