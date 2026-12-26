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

#ifndef RUBIKS_TABLES_H
#define RUBIKS_TABLES_H

#include "common.h"
#include "coord.h"

#define N_P2_MOVES 10

typedef struct
{
	uint16_t twist_mt [N_TWIST] [N_MOVES];
	uint16_t flip_mt [N_FLIP] [N_MOVES];
	uint16_t slice_mt [N_SLICE] [N_MOVES];
	uint16_t cperm_mt [N_PERM8] [N_MOVES];
	uint16_t ep8_mt [N_PERM8] [N_P2_MOVES];
	uint16_t sperm_mt [N_SLICE_PERM] [N_P2_MOVES];
	uint8_t prune_twist_slice [N_TWIST * N_SLICE];
	uint8_t prune_flip_slice [N_FLIP * N_SLICE];
	uint8_t prune_cperm_sperm [N_PERM8 * N_SLICE_PERM];
	uint8_t prune_ep8_sperm [N_PERM8 * N_SLICE_PERM];
} Tables;

extern const Move P2_MOVES [N_P2_MOVES];

extern Tables g_tables;
#define TABLES (&g_tables)

Result tables_init (void);

static inline int phase1_bound (const Tables * t , int twist , int flip , int slice)
{
	int a = t -> prune_twist_slice [twist * N_SLICE + slice];
	int b = t -> prune_flip_slice [flip * N_SLICE + slice];
	return a > b ? a : b;
}

static inline int phase2_bound (const Tables * t , int cperm , int ep8 , int sperm)
{
	int a = t -> prune_cperm_sperm [cperm * N_SLICE_PERM + sperm];
	int b = t -> prune_ep8_sperm [ep8 * N_SLICE_PERM + sperm];
	return a > b ? a : b;
}

#endif
