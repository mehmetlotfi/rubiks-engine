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

#include "tables.h"
#include "cubie.h"
#include "string.h"

const Move P2_MOVES [N_P2_MOVES] = {
	MAKE_MOVE (FACE_U , 1) , MAKE_MOVE (FACE_U , 2) , MAKE_MOVE (FACE_U , 3) ,
	MAKE_MOVE (FACE_D , 1) , MAKE_MOVE (FACE_D , 2) , MAKE_MOVE (FACE_D , 3) ,
	MAKE_MOVE (FACE_R , 2) , MAKE_MOVE (FACE_L , 2) , MAKE_MOVE (FACE_F , 2) , MAKE_MOVE (FACE_B , 2)
};

Tables g_tables;
static bool built = false;

static void build_move_tables (Tables * t)
{
	Cubie base , c;
	for (int v = 0; v < N_TWIST; v++)
	{
		cubie_identity (&base);
		coord_set_twist (&base , v);
		for (int m = 0; m < N_MOVES; m++)
		{
			c = base;
			cubie_do_move (&c , (Move) m);
			t -> twist_mt [v] [m] = (uint16_t) coord_twist (&c);
		}
	}
	for (int v = 0; v < N_FLIP; v++)
	{
		cubie_identity (&base);
		coord_set_flip (&base , v);
		for (int m = 0; m < N_MOVES; m++)
		{
			c = base;
			cubie_do_move (&c , (Move) m);
			t -> flip_mt [v] [m] = (uint16_t) coord_flip (&c);
		}
	}
	for (int v = 0; v < N_SLICE; v++)
	{
		cubie_identity (&base);
		coord_set_slice (&base , v);
		for (int m = 0; m < N_MOVES; m++)
		{
			c = base;
			cubie_do_move (&c , (Move) m);
			t -> slice_mt [v] [m] = (uint16_t) coord_slice (&c);
		}
	}
	for (int v = 0; v < N_PERM8; v++)
	{
		cubie_identity (&base);
		coord_set_cperm (&base , v);
		for (int m = 0; m < N_MOVES; m++)
		{
			c = base;
			cubie_do_move (&c , (Move) m);
			t -> cperm_mt [v] [m] = (uint16_t) coord_cperm (&c);
		}
		cubie_identity (&base);
		coord_set_ep8 (&base , v);
		for (int k = 0; k < N_P2_MOVES; k++)
		{
			c = base;
			cubie_do_move (&c , P2_MOVES [k]);
			t -> ep8_mt [v] [k] = (uint16_t) coord_ep8 (&c);
		}
	}
	for (int v = 0; v < N_SLICE_PERM; v++)
	{
		cubie_identity (&base);
		coord_set_slice_perm (&base , v);
		for (int k = 0; k < N_P2_MOVES; k++)
		{
			c = base;
			cubie_do_move (&c , P2_MOVES [k]);
			t -> sperm_mt [v] [k] = (uint16_t) coord_slice_perm (&c);
		}
	}
}

typedef uint32_t (*StepFn)(const Tables * t , uint32_t idx , int k);

static uint32_t step_twist_slice (const Tables * t , uint32_t i , int k)
{
	return (uint32_t) t -> twist_mt [i / N_SLICE] [k] * N_SLICE + t -> slice_mt [i % N_SLICE] [k];
}
static uint32_t step_flip_slice (const Tables * t , uint32_t i , int k)
{
	return (uint32_t) t -> flip_mt [i / N_SLICE] [k] * N_SLICE + t -> slice_mt [i % N_SLICE] [k];
}
static uint32_t step_cperm_sperm (const Tables * t , uint32_t i , int k)
{
	return (uint32_t) t -> cperm_mt [i / N_SLICE_PERM] [P2_MOVES [k]] * N_SLICE_PERM +
	t -> sperm_mt [i % N_SLICE_PERM] [k];
}
static uint32_t step_ep8_sperm (const Tables * t , uint32_t i , int k)
{
	return (uint32_t) t -> ep8_mt [i / N_SLICE_PERM] [k] * N_SLICE_PERM +
	t -> sperm_mt [i % N_SLICE_PERM] [k];
}

static void build_prune (const Tables * t , uint8_t * table , uint32_t size ,
StepFn step , int n_moves)
{
	memset (table , 255 , size);
	table [0] = 0;
	for (int depth = 0;; depth++)
	{
		uint32_t added = 0;
		for (uint32_t i = 0; i < size; i++)
		{
			if (table [i] != depth) continue;
			for (int k = 0; k < n_moves; k++)
			{
				uint32_t j = step (t , i , k);
				if (table [j] == 255)
				{
					table [j] = (uint8_t)(depth + 1);
					added++;
				}
			}
		}
		if (added == 0) break;
	}
}

Result tables_init (void)
{
	if (built) return RS_OK;
	cubie_init ();
	Tables * t = &g_tables;
	build_move_tables (t);
	build_prune (t , t -> prune_twist_slice , N_TWIST * N_SLICE , step_twist_slice , N_MOVES);
	build_prune (t , t -> prune_flip_slice , N_FLIP * N_SLICE , step_flip_slice , N_MOVES);
	build_prune (t , t -> prune_cperm_sperm , N_PERM8 * N_SLICE_PERM , step_cperm_sperm , N_P2_MOVES);
	build_prune (t , t -> prune_ep8_sperm , N_PERM8 * N_SLICE_PERM , step_ep8_sperm , N_P2_MOVES);
	built = true;
	return RS_OK;
}
