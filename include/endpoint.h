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

#ifndef RUBIKS_ENDPOINT_H
#define RUBIKS_ENDPOINT_H

#include "common.h"
#include "defaults.h"

#define ENDPOINT_DEFAULT_PORT DEFAULT_PORT
#define ENDPOINT_HOST_MAX     64
#define ENDPOINT_PORT_MAX     8

typedef struct
{
	char host [ENDPOINT_HOST_MAX];
	char port [ENDPOINT_PORT_MAX];
	bool wildcard;
} Endpoint;

Result endpoint_parse (int n , const char * const * operands , Endpoint * out ,
char * err , size_t err_size);

#endif
