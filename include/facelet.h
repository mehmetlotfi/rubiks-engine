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

#ifndef RUBIKS_FACELET_H
#define RUBIKS_FACELET_H

#include "common.h"
#include "cubie.h"

typedef enum
{
	FL_OK = 0 ,
	FL_BAD_LENGTH ,
	FL_BAD_CENTERS ,
	FL_BAD_COUNTS ,
	FL_BAD_PIECE ,
	FL_DUP_PIECE ,
	FL_FLIP ,
	FL_TWIST ,
	FL_PARITY
} FaceletError;

const char * facelet_error_code (FaceletError e);

FaceletError facelet_parse (const char * text , Cubie * cube , char * normalised ,
char * message , size_t message_size);

void facelet_from_cubie (const Cubie * c , char * out);

static inline int facelet_face_of (int i)
{
	return i / 9;
}

#endif
