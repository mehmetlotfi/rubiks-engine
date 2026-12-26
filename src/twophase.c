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

#include "twophase.h"
#include "tables.h"
#include "stdlib.h"
#include "string.h"

typedef struct
{
	const Tables * t;
	const TwoPhaseParams * p;
	SearchControl * ctl;
	Cubie start;
	double t_begin;
	Move path [MAX_SOLUTION];
	Move best [MAX_SOLUTION];
	int best_len;
	int bound;
	int initial_bound;
	bool found;
	bool stop;
	uint64_t nodes;
} TP;

static bool is_p2_move (Move m)
{
	for (int k = 0; k < N_P2_MOVES; k++) if (P2_MOVES [k] == m) return true;
	return false;
}

static bool move_allowed_after (int next_face , int last_face)
{
	if (last_face < 0) return true;
	if (next_face == last_face) return false;
	if (next_face % 3 == last_face % 3 && next_face < last_face) return false;
	return true;
}

static void sync_bound (TP * tp)
{
	if (tp -> p -> shared_best == NULL) return;
	int g = atomic_load_explicit (tp -> p -> shared_best , memory_order_relaxed);
	if (g < tp -> bound) tp -> bound = g;
}

static void check_stop (TP * tp)
{
	if (atomic_load_explicit (&tp -> ctl -> cancel , memory_order_relaxed))
	{
		tp -> stop = true;
		return;
	}
	sync_bound (tp);
	if ((tp -> found || tp -> bound < tp -> initial_bound) && tp -> p -> time_limit_ms > 0 &&
	now_ms () - tp -> t_begin >= tp -> p -> time_limit_ms)
		tp -> stop = true;
}

static bool dfs2 (TP * tp , int depth , int remaining , int cp , int ep , int sp , int last_face)
{
	const Tables * t = tp -> t;
	int h = phase2_bound (t , cp , ep , sp);
	if (h > remaining) return false;
	if (remaining == 0) return true;
	for (int k = 0; k < N_P2_MOVES; k++)
	{
		Move m = P2_MOVES [k];
		if (!move_allowed_after (MOVE_FACE (m) , last_face)) continue;
		tp -> path [depth] = m;
		if ((++tp -> nodes & 0xFFF) == 0) check_stop (tp);
		if (tp -> stop) return false;
		if (dfs2 (tp , depth + 1 , remaining - 1 ,
		t -> cperm_mt [cp] [m] , t -> ep8_mt [ep] [k] , t -> sperm_mt [sp] [k] , MOVE_FACE (m)))
			return true;
	}
	return false;
}

static void try_phase2 (TP * tp , int len1)
{
	sync_bound (tp);
	int limit2 = tp -> bound - 1 - len1;
	if (limit2 < 0) return;
	Cubie c = tp -> start;
	cubie_do_moves (&c , tp -> path , (size_t) len1);
	int cp = coord_cperm (&c) , ep = coord_ep8 (&c) , sp = coord_slice_perm (&c);
	int last_face = len1 > 0 ? MOVE_FACE (tp -> path [len1 - 1]) : -1;
	int h = phase2_bound (tp -> t , cp , ep , sp);
	for (int d2 = h; d2 <= limit2; d2++)
	{
		if (dfs2 (tp , len1 , d2 , cp , ep , sp , last_face))
		{
			int total = len1 + d2;
			memcpy (tp -> best , tp -> path , (size_t) total);
			tp -> best_len = total;
			tp -> bound = total;
			tp -> found = true;
			if (tp -> p -> shared_best != NULL)
			{
				int g = atomic_load (tp -> p -> shared_best);
				while (total < g && !atomic_compare_exchange_weak (tp -> p -> shared_best , &g , total))
				{
				}
			}
			atomic_store (&tp -> ctl -> best_len , total);
			if (tp -> p -> first_only ||
			(tp -> p -> target_len > 0 && total <= tp -> p -> target_len))
				tp -> stop = true;
			return;
		}
		if (tp -> stop) return;
	}
}

static void dfs1 (TP * tp , int depth , int remaining , int tw , int fl , int sl , int last_face)
{
	const Tables * t = tp -> t;
	if (phase1_bound (t , tw , fl , sl) > remaining) return;
	if (remaining == 0)
	{
		if (depth > 0 && is_p2_move (tp -> path [depth - 1])) return;
		if (depth == 0 && tp -> p -> n_parts > 1 && tp -> p -> part != 0) return;
		try_phase2 (tp , depth);
		return;
	}
	for (int m = 0; m < N_MOVES && !tp -> stop; m++)
	{
		if (!move_allowed_after (MOVE_FACE (m) , last_face)) continue;
		if (tp -> p -> n_parts > 1 && (depth == 1 || (depth == 0 && remaining == 1)))
		{
			int idx = depth == 1 ? tp -> path [0] * N_MOVES + m : m;
			if (idx % tp -> p -> n_parts != tp -> p -> part) continue;
		}
		tp -> path [depth] = (Move) m;
		if ((++tp -> nodes & 0xFFF) == 0) check_stop (tp);
		dfs1 (tp , depth + 1 , remaining - 1 ,
		t -> twist_mt [tw] [m] , t -> flip_mt [fl] [m] , t -> slice_mt [sl] [m] , MOVE_FACE (m));
	}
}

Result twophase_solve (const Cubie * cube , const TwoPhaseParams * params ,
SearchControl * ctl , TwoPhaseResult * out)
{
	if (cube == NULL || params == NULL || ctl == NULL || out == NULL) return RS_ERR_ARG;
	if (cubie_verify (cube) != CUBIE_OK) return RS_ERR_ARG;
	TP * tp = calloc (1 , sizeof (*tp));
	if (tp == NULL) return RS_ERR_MEMORY;
	tp -> t = TABLES;
	tp -> p = params;
	tp -> ctl = ctl;
	tp -> start = *cube;
	tp -> t_begin = now_ms ();
	int max_len = params -> max_len > 0 && params -> max_len <= 30 ? params -> max_len : 30;
	tp -> best_len = max_len + 1;
	tp -> bound = tp -> initial_bound = max_len + 1;
	int tw = coord_twist (cube) , fl = coord_flip (cube) , sl = coord_slice (cube);
	for (int len1 = 0; len1 < tp -> bound && !tp -> stop; len1++)
	{
		dfs1 (tp , 0 , len1 , tw , fl , sl , -1);
		sync_bound (tp);
	}
	memset (out , 0 , sizeof (*out));
	out -> found = tp -> found;
	out -> len = tp -> found ? tp -> best_len : 0;
	out -> exhausted = !tp -> stop;
	out -> nodes = tp -> nodes;
	if (tp -> found) memcpy (out -> moves , tp -> best , (size_t) tp -> best_len);
	atomic_fetch_add (&ctl -> nodes , tp -> nodes);
	free (tp);
	return RS_OK;
}
