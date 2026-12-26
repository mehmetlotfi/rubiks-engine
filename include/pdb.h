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

#ifndef RUBIKS_PDB_H
#define RUBIKS_PDB_H

#include "common.h"
#include "cubie.h"
#include "stdatomic.h"

#define PDB_CORNER_STATES  (40320u * 2187u)
#define PDB_EDGE_STATES    (665280u * 64u)

typedef struct
{
	uint8_t * corner;
	uint8_t * edge_a;
	uint8_t * edge_b;
} PatternDb;

typedef enum
{
	PDB_IDLE = 0 , PDB_LOADING , PDB_BUILDING , PDB_READY , PDB_FAILED
} PdbState;

typedef struct
{
	atomic_int state;
	atomic_int step;
	atomic_int depth;
	atomic_bool from_cache;
} PdbStatus;

typedef struct
{
	uint8_t pos [6];
	uint8_t ori [6];
} EdgeGroup;

void edgegroup_from_cubie (const Cubie * c , int first_piece , EdgeGroup * g);
void edgegroup_move (const EdgeGroup * in , Move m , EdgeGroup * out);
uint32_t edgegroup_index (const EdgeGroup * g);

static inline uint32_t corner_index (int cperm , int twist)
{
	return (uint32_t) cperm * 2187u + (uint32_t) twist;
}

static inline unsigned pdb_get (const uint8_t * table , uint32_t i)
{
	return (table [i >> 1] >> ((i & 1u) << 2)) & 15u;
}

void pdb_init_status (PdbStatus * s);

Result pdb_prepare (PatternDb * db , const char * cache_dir , PdbStatus * status ,
atomic_bool *cancel , char * err , size_t err_size);

void pdb_free (PatternDb * db);

void pdb_histogram (const uint8_t * table , uint32_t states , uint64_t hist [16]);

#endif
