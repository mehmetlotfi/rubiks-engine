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

#ifndef RUBIKS_CUBIE_H
#define RUBIKS_CUBIE_H

#include "common.h"

typedef struct
{
	uint8_t cp [N_CORNERS];
	uint8_t co [N_CORNERS];
	uint8_t ep [N_EDGES];
	uint8_t eo [N_EDGES];
} Cubie;

enum
{
	URF , UFL , ULB , UBR , DFR , DLF , DBL , DRB
};
enum
{
	UR , UF , UL , UB , DR , DF , DL , DB , FR , FL , BL , BR
};

void cubie_identity (Cubie * c);

void cubie_apply (const Cubie * a , const Cubie * b , Cubie * out);

void cubie_init (void);
const Cubie * cubie_move (Move m);

void cubie_do_move (Cubie * c , Move m);
void cubie_do_moves (Cubie * c , const Move * m , size_t n);

void cubie_inverse (const Cubie * c , Cubie * out);

bool cubie_equal (const Cubie * a , const Cubie * b);
bool cubie_is_solved (const Cubie * c);

int cubie_corner_parity (const Cubie * c);
int cubie_edge_parity (const Cubie * c);

typedef enum
{
	CUBIE_OK = 0 ,
	CUBIE_DUP_EDGE ,
	CUBIE_DUP_CORNER ,
	CUBIE_FLIP ,
	CUBIE_TWIST ,
	CUBIE_PARITY
} CubieError;

CubieError cubie_verify (const Cubie * c);

uint64_t rng_next (uint64_t * rng);
void cubie_random (Cubie * c , uint64_t * rng);

#endif
