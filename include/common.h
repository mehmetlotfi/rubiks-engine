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

#ifndef RUBIKS_COMMON_H
#define RUBIKS_COMMON_H

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#if defined(__NetBSD__) && !defined(_NETBSD_SOURCE)
#define _NETBSD_SOURCE 1
#endif

#include "stdbool.h"
#include "stddef.h"
#include "stdint.h"

#define N_FACES      6
#define N_FACELETS   54
#define N_CORNERS    8
#define N_EDGES      12
#define N_MOVES      18
#define GODS_NUMBER  20
#define MAX_SOLUTION 48
#define MAX_RESULT_MOVES 512

typedef enum
{
	FACE_U = 0 , FACE_R , FACE_F , FACE_D , FACE_L , FACE_B
} Face;

typedef uint8_t Move;
#define MOVE_FACE(m)   ((m) / 3)
#define MOVE_POWER(m)  ((m) % 3 + 1)
#define MAKE_MOVE(face, power) ((Move)((face) * 3 + (power) - 1))

typedef enum
{
	RS_OK = 0 ,
	RS_ERR_ARG = -1 ,
	RS_ERR_STATE = -2 ,
	RS_ERR_MEMORY = -3 ,
	RS_ERR_THREAD = -4 ,
	RS_ERR_INTERNAL = -5 ,
	RS_ERR_IO = -6 ,
	RS_ERR_BUSY = -7 ,
	RS_ERR_CANCELLED = -8
} Result;

#define STR_(x) #x
#define STR(x)  STR_(x)
#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

#endif
