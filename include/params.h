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

#ifndef RUBIKS_PARAMS_H
#define RUBIKS_PARAMS_H

#include "common.h"
#include "http.h"

#define PARAMS_MAX     24
#define PARAM_KEY_MAX  24
#define PARAM_VAL_MAX  768

typedef struct
{
	int count;
	char key [PARAMS_MAX] [PARAM_KEY_MAX];
	char val [PARAMS_MAX] [PARAM_VAL_MAX];
} Params;

bool params_from_request (Params * p , const HttpRequest * req , char * err , size_t err_size);

const char * params_get (const Params * p , const char * key);

int params_int (const Params * p , const char * key , long min , long max , long * out);
int params_double (const Params * p , const char * key , double min , double max , double * out);
int params_bool (const Params * p , const char * key , bool * out);

void url_decode (char * s);

#endif
