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

#include "solve.h"
#include "defaults.h"
#include "lbl.h"
#include "moves.h"
#include "optimal.h"
#include "symmetry.h"
#include "tables.h"
#include "twophase.h"
#include "pthread.h"
#include "stdlib.h"
#include "stdio.h"
#include "string.h"
#include "time.h"

typedef struct
{
	const char * name;
	const char * description;
	int probe_depth;
	double probe_ms;
	double default_ms;
	int target_len;
	bool pair;
	double blend;
} LevelInfo;

static const LevelInfo LEVELS [LEVEL_MAX + 1] = {
	{ "invalid" , "" , 0 , 0 , 0 , 0 , false , 0.0 } ,
	{ "fast" , "layer-by-layer beginner method (the algorithm of rubiks-solver), a fraction of a second (about 190 moves)" ,
		DEFAULT_L1_PROBE_DEPTH , DEFAULT_L1_PROBE_MS , DEFAULT_L1_TIME_MS , DEFAULT_L1_TARGET_LEN , DEFAULT_L1_INVERSE , 0.0 } ,
	{ "balanced" , "blend: the first part of the layer-by-layer solution, the rest by two-phase; 1/3 of the way from fast to optimal (about 130 moves)" ,
		DEFAULT_L2_PROBE_DEPTH , DEFAULT_L2_PROBE_MS , DEFAULT_L2_TIME_MS , DEFAULT_L2_TARGET_LEN , DEFAULT_L2_INVERSE , DEFAULT_L2_BLEND } ,
	{ "deep" , "blend: the first part of the layer-by-layer solution, the rest by two-phase; 2/3 of the way from fast to optimal (about 75 moves)" ,
		DEFAULT_L3_PROBE_DEPTH , DEFAULT_L3_PROBE_MS , DEFAULT_L3_TIME_MS , DEFAULT_L3_TARGET_LEN , DEFAULT_L3_INVERSE , DEFAULT_L3_BLEND } ,
	{ "optimal" , "two-phase upper bound, then parallel IDA* with pattern databases (threads and processes): the shortest solution (17.7 moves on average)" ,
		DEFAULT_L4_PROBE_DEPTH , DEFAULT_L4_PROBE_MS , DEFAULT_L4_TIME_MS , DEFAULT_L4_TARGET_LEN , DEFAULT_L4_INVERSE , 1.0 }
};

const char * level_name (int level)
{
	return level >= LEVEL_MIN && level <= LEVEL_MAX ? LEVELS [level].name : "invalid";
}
const char * level_description (int level)
{
	return level >= LEVEL_MIN && level <= LEVEL_MAX ? LEVELS [level].description : "";
}
double level_default_time_ms (int level)
{
	return level >= LEVEL_MIN && level <= LEVEL_MAX ? LEVELS [level].default_ms : 0;
}
double level_blend (int level)
{
	return level >= LEVEL_MIN && level <= LEVEL_MAX ? LEVELS [level].blend : 0;
}

static void set_algorithm (SolveResult * r , const char * name)
{
	snprintf (r -> algorithm , sizeof r -> algorithm , "%s" , name);
}

static void take_solution (SolveResult * r , const Move * m , int len)
{
	memcpy (r -> moves , m , (size_t) len);
	r -> len = len;
}

typedef struct
{
	Cubie cube;
	int view;
	TwoPhaseParams params;
	SearchControl ctl;
	TwoPhaseResult result;
	atomic_bool done;
} TeamJob;

static void * team_thread (void * arg)
{
	TeamJob * j = arg;
	(void) twophase_solve (&j -> cube , &j -> params , &j -> ctl , &j -> result);
	atomic_store (&j -> done , true);
	return NULL;
}

static void plan_team (int threads , int * views , int * parts)
{
	if (threads < 1) threads = 1;
	int v = threads < 2 ? 2 : (threads > N_VARIANTS ? N_VARIANTS : threads);
	int p = threads / v;
	if (p < 1) p = 1;
	if (p > 8) p = 8;
	*views = v;
	*parts = p;
}

static const char * team_name (int views)
{
	return views <= 1 ? "two-phase" : (views == 2 ? "two-phase+inverse" : "two-phase+symmetries");
}

static Result run_team (const Cubie * cube , const TwoPhaseParams * p , int views , int parts ,
SearchControl * ctl , TwoPhaseResult * out)
{
	if (views <= 1 && parts <= 1) return twophase_solve (cube , p , ctl , out);
	int n = views * parts;
	TeamJob * jobs = calloc ((size_t) n , sizeof (*jobs));
	pthread_t * tids = calloc ((size_t) n , sizeof (*tids));
	bool * started = calloc ((size_t) n , sizeof (*started));
	if (jobs == NULL || tids == NULL || started == NULL)
	{
		free (jobs);
		free (tids);
		free (started);
		return RS_ERR_MEMORY;
	}
	atomic_int shared;
	atomic_init (&shared , (p -> max_len > 0 && p -> max_len <= 30 ? p -> max_len : 30) + 1);
	for (int v = 0; v < views; v++)
		for (int k = 0; k < parts; k++)
		{
			TeamJob * j = &jobs [v * parts + k];
			variant_cube (cube , v , &j -> cube);
			j -> view = v;
			j -> params = *p;
			j -> params.shared_best = &shared;
			j -> params.part = k;
			j -> params.n_parts = parts;
			search_ctl_init (&j -> ctl);
			atomic_init (&j -> done , false);
		}
	int running = 0;
	for (int i = 0; i < n; i++)
	{
		started [i] = pthread_create (&tids [i] , NULL , team_thread , &jobs [i]) == 0;
		if (started [i]) running++;
		else atomic_store (&jobs [i].done , true);
	}
	if (running == 0)
	{
		free (jobs);
		free (tids);
		free (started);
		return twophase_solve (cube , p , ctl , out);
	}
	for (;;)
	{
		bool all_done = true;
		for (int i = 0; i < n; i++) if (!atomic_load (&jobs [i].done))
			{
				all_done = false;
				break;
			}
		if (all_done) break;
		struct timespec ts = { 0 , 2 * 1000 * 1000 };
		nanosleep (&ts , NULL);
		if (atomic_load (&ctl -> cancel))
			for (int i = 0; i < n; i++) atomic_store (&jobs [i].ctl.cancel , true);
		int best = atomic_load (&shared);
		if (best <= (p -> max_len > 0 && p -> max_len <= 30 ? p -> max_len : 30)) atomic_store (&ctl -> best_len , best);
		if (p -> target_len > 0 && best <= p -> target_len)
			for (int i = 0; i < n; i++) atomic_store (&jobs [i].ctl.cancel , true);
	}
	for (int i = 0; i < n; i++) if (started [i]) pthread_join (tids [i] , NULL);
	memset (out , 0 , sizeof (*out));
	int pick = -1;
	bool exhausted = true;
	for (int i = 0; i < n; i++)
	{
		out -> nodes += jobs [i].result.nodes;
		if (!jobs [i].result.exhausted) exhausted = false;
		if (jobs [i].result.found && (pick < 0 || jobs [i].result.len < jobs [pick].result.len)) pick = i;
	}
	if (pick >= 0)
	{
		out -> found = true;
		out -> len = jobs [pick].result.len;
		variant_solution (jobs [pick].view , jobs [pick].result.moves , out -> len , out -> moves);
	}
	out -> exhausted = exhausted;
	atomic_fetch_add (&ctl -> nodes , out -> nodes);
	free (jobs);
	free (tids);
	free (started);
	return RS_OK;
}

static int best_view (const PatternDb * db , const Cubie * cube , int * max_bound)
{
	int best = 0 , hmax = -1;
	for (int v = 0; v < N_VARIANTS; v++)
	{
		Cubie vc;
		variant_cube (cube , v , &vc);
		int h = optimal_root_bound (db , &vc);
		if (h > hmax)
		{
			hmax = h;
			best = v;
		}
	}
	*max_bound = hmax;
	return best;
}

typedef struct
{
	Move moves [MAX_RESULT_MOVES];
	int len;
} MoveSeq;

static int join_moves (const Move * head , int hn , const Move * tail , int tn , Move * out)
{
	int n = 0;
	for (int i = 0; i < hn && n < MAX_RESULT_MOVES; i++) out [n++] = head [i];
	for (int i = 0; i < tn; i++)
	{
		Move t = tail [i];
		bool has = true;
		while (n > 0 && MOVE_FACE (out [n - 1]) == MOVE_FACE (t))
		{
			int q = (MOVE_POWER (out [n - 1]) + MOVE_POWER (t)) % 4;
			n--;
			if (q == 0)
			{
				has = false;
				break;
			}
			t = MAKE_MOVE (MOVE_FACE (t) , q);
		}
		if (has && n < MAX_RESULT_MOVES) out [n++] = t;
	}
	return n;
}

static bool blend_try (const Cubie * cube , const Move * lbl , int m , MoveSeq * out , uint64_t * nodes)
{
	Cubie rest = *cube;
	cubie_do_moves (&rest , lbl , (size_t) m);
	TwoPhaseResult tr;
	memset (&tr , 0 , sizeof tr);
	if (!cubie_is_solved (&rest))
	{
		SearchControl own;
		search_ctl_init (&own);
		TwoPhaseParams tp = { .max_len = DEFAULT_TWOPHASE_MAX_LEN , .target_len = 0 , .first_only = true , .time_limit_ms = 0.0 };
		if (twophase_solve (&rest , &tp , &own , &tr) != RS_OK || !tr.found) return false;
		*nodes += tr.nodes;
	}
	out -> len = join_moves (lbl , m , tr.moves , tr.found ? tr.len : 0 , out -> moves);
	return true;
}

static void blend_search (const Cubie * cube , const Move * lbl , int L , int target , double budget_ms ,
SearchControl * ctl , MoveSeq * best , uint64_t * nodes)
{
	double t0 = now_ms ();
	memcpy (best -> moves , lbl , (size_t) L);
	best -> len = L;
	int best_err = L - target;
	int m_below = -1 , m_above = L;
	int m = target - 20;
	if (m < 0) m = 0;
	if (m > L) m = L;
	bool seen [MAX_RESULT_MOVES + 1];
	memset (seen , 0 , sizeof seen);
	MoveSeq cand;
	for (int tries = 0; tries < DEFAULT_BLEND_TRIES; tries++)
	{
		if (atomic_load (&ctl -> cancel)) break;
		if (tries > 0 && budget_ms > 0 && now_ms () - t0 >= budget_ms) break;
		seen [m] = true;
		if (!blend_try (cube , lbl , m , &cand , nodes)) break;
		int err = cand.len - target;
		int aerr = err < 0 ? -err : err;
		if (aerr < best_err || (aerr == best_err && cand.len < best -> len))
		{
			memcpy (best -> moves , cand.moves , (size_t) cand.len);
			best -> len = cand.len;
			best_err = aerr;
			atomic_store (&ctl -> best_len , best -> len);
		}
		if (err == 0) break;
		if (err < 0)
		{
			if (m > m_below) m_below = m;
		}
		else
		{
			if (m < m_above) m_above = m;
		}
		int next = m - err;
		if (next <= m_below || next >= m_above) next = (m_below + m_above) / 2;
		if (next < 0) next = 0;
		if (next > L) next = L;
		if (seen [next])
		{
			int alt = err < 0 ? next + 1 : next - 1;
			if (alt < 0 || alt > L || seen [alt]) break;
			next = alt;
		}
		m = next;
	}
}

Result solve_cube (const Cubie * cube , const SolveOptions * opt ,
SearchControl * ctl , SolveResult * res)
{
	if (cube == NULL || opt == NULL || ctl == NULL || res == NULL) return RS_ERR_ARG;
	if (opt -> level < LEVEL_MIN || opt -> level > LEVEL_MAX) return RS_ERR_ARG;
	if (cubie_verify (cube) != CUBIE_OK) return RS_ERR_ARG;
	const LevelInfo * lv = &LEVELS [opt -> level];
	double t0 = now_ms ();
	double budget = opt -> time_limit_ms > 0 ? opt -> time_limit_ms : lv -> default_ms;
	memset (res , 0 , sizeof (*res));
	res -> level = opt -> level;
	res -> len = -1;
	if (cubie_is_solved (cube))
	{
		res -> len = 0;
		res -> optimal = true;
		res -> lower_bound = 0;
		set_algorithm (res , "identity");
		atomic_store (&ctl -> best_len , 0);
		atomic_store (&ctl -> stage , STAGE_FINISHED);
		return RS_OK;
	}
	int shortest = -1;
	if (lv -> probe_depth > 0)
	{
		atomic_store (&ctl -> stage , STAGE_PROBE);
		OptimalParams op = { .db = NULL , .max_depth = lv -> probe_depth , .threads = 1 , .time_limit_ms = lv -> probe_ms };
		OptimalResult orr;
		if (optimal_search (cube , &op , ctl , &orr) == RS_OK)
		{
			res -> lower_bound = orr.lower_bound;
			if (orr.found)
			{
				if (opt -> level == 2 || opt -> level == 3)
				{
					shortest = orr.len;
				}
				else
				{
					take_solution (res , orr.moves , orr.len);
					res -> optimal = true;
					res -> lower_bound = orr.len;
					set_algorithm (res , "ida-star-probe");
					atomic_store (&ctl -> best_len , orr.len);
					goto finish;
				}
			}
		}
		if (atomic_load (&ctl -> cancel))
		{
			atomic_store (&ctl -> stage , STAGE_FINISHED);
			return RS_ERR_CANCELLED;
		}
	}
	if (opt -> level <= 3)
	{
		atomic_store (&ctl -> stage , STAGE_LBL);
		LblSolution * ls = malloc (sizeof *ls);
		if (ls == NULL)
		{
			atomic_store (&ctl -> stage , STAGE_FINISHED);
			return RS_ERR_MEMORY;
		}
		Result rc = lbl_solve (cube , &ctl -> cancel , ls);
		if (rc == RS_OK)
		{
			atomic_store (&ctl -> best_len , ls -> len);
			int L = ls -> len;
			if (opt -> level == 1)
			{
				take_solution (res , ls -> moves , L);
				set_algorithm (res , "layer-by-layer");
			}
			else
			{
				int ref = shortest >= 0 ? shortest : (res -> lower_bound > DEFAULT_BLEND_REF_LEN ? res -> lower_bound : DEFAULT_BLEND_REF_LEN);
				int target = L - (int)(lv -> blend * (double)(L - ref) + 0.5);
				if (target < ref) target = ref;
				MoveSeq * best = malloc (sizeof *best);
				if (best == NULL)
				{
					free (ls);
					atomic_store (&ctl -> stage , STAGE_FINISHED);
					return RS_ERR_MEMORY;
				}
				if (target >= L)
				{
					memcpy (best -> moves , ls -> moves , (size_t) L);
					best -> len = L;
				}
				else
				{
					atomic_store (&ctl -> stage , STAGE_TWOPHASE);
					uint64_t nodes = 0;
					blend_search (cube , ls -> moves , L , target , budget , ctl , best , &nodes);
					res -> nodes += nodes;
				}
				take_solution (res , best -> moves , best -> len);
				set_algorithm (res , best -> len == L ? "layer-by-layer" : "layer-by-layer + two-phase");
				free (best);
			}
		}
		else if (rc == RS_ERR_CANCELLED || atomic_load (&ctl -> cancel))
		{
			free (ls);
			atomic_store (&ctl -> stage , STAGE_FINISHED);
			return RS_ERR_CANCELLED;
		}
		else
		{
			atomic_store (&ctl -> stage , STAGE_TWOPHASE);
			TwoPhaseParams tp = { .max_len = DEFAULT_TWOPHASE_MAX_LEN , .target_len = 0 , .first_only = true , .time_limit_ms = 0.0 };
			TwoPhaseResult tr;
			if (twophase_solve (cube , &tp , ctl , &tr) != RS_OK || !tr.found)
			{
				free (ls);
				atomic_store (&ctl -> stage , STAGE_FINISHED);
				return atomic_load (&ctl -> cancel) ? RS_ERR_CANCELLED : RS_ERR_INTERNAL;
			}
			take_solution (res , tr.moves , tr.len);
			set_algorithm (res , "two-phase (fallback)");
		}
		free (ls);
		if (res -> len <= res -> lower_bound) res -> optimal = true;
		goto finish;
	}
	atomic_store (&ctl -> stage , STAGE_TWOPHASE);
	{
		TwoPhaseParams tp = { .max_len = DEFAULT_TWOPHASE_MAX_LEN , .target_len = lv -> target_len ,
			.first_only = false , .time_limit_ms = 0.0 };
		double share = budget * DEFAULT_L4_TWOPHASE_SHARE;
		if (share > DEFAULT_L4_TWOPHASE_MAX_MS) share = DEFAULT_L4_TWOPHASE_MAX_MS;
		if (share < DEFAULT_L4_TWOPHASE_MIN_MS) share = DEFAULT_L4_TWOPHASE_MIN_MS;
		tp.time_limit_ms = share;
		int views , parts;
		plan_team (opt -> threads > 0 ? opt -> threads : 1 , &views , &parts);
		TwoPhaseResult tr;
		Result rc = run_team (cube , &tp , views , parts , ctl , &tr);
		if (rc != RS_OK) return rc;
		res -> nodes += tr.nodes;
		if (tr.found)
		{
			take_solution (res , tr.moves , tr.len);
			set_algorithm (res , team_name (views));
			atomic_store (&ctl -> best_len , tr.len);
		}
		else
		{
			atomic_store (&ctl -> stage , STAGE_FINISHED);
			return atomic_load (&ctl -> cancel) ? RS_ERR_CANCELLED : RS_ERR_INTERNAL;
		}
	}
	if (res -> len <= res -> lower_bound) res -> optimal = true;
	if (!res -> optimal && !atomic_load (&ctl -> cancel))
	{
		atomic_store (&ctl -> stage , STAGE_TABLES);
		double left = budget - (now_ms () - t0);
		const PatternDb * db = NULL;
		if (opt -> store != NULL && left > 0) db = tablestore_wait (opt -> store , left , &ctl -> cancel);
		if (db == NULL)
		{
			res -> tables_missing = true;
			if (left <= 0 || now_ms () - t0 >= budget) res -> timed_out = true;
		}
		else
		{
			left = budget - (now_ms () - t0);
			if (left <= 0)
			{
				res -> timed_out = true;
			}
			else
			{
				atomic_store (&ctl -> stage , STAGE_OPTIMAL);
				int hmax = 0;
				int view = best_view (db , cube , &hmax);
				Cubie vcube;
				variant_cube (cube , view , &vcube);
				int th = opt -> threads > 0 ? opt -> threads : 1;
				int procs = opt -> processes > 0 ? opt -> processes : (th >= 8 ? th / 4 : 1);
				if (procs > th) procs = th;
				OptimalParams op = { .db = db , .max_depth = res -> len - 1 , .threads = th , .time_limit_ms = left ,
					.start_depth = hmax , .processes = procs };
				OptimalResult orr;
				if (optimal_search (&vcube , &op , ctl , &orr) == RS_OK)
				{
					res -> nodes += orr.nodes;
					if (orr.found)
					{
						Move back [MAX_SOLUTION];
						variant_solution (view , orr.moves , orr.len , back);
						take_solution (res , back , orr.len);
						res -> optimal = true;
						res -> lower_bound = orr.len;
						set_algorithm (res , "ida-star-pdb");
					}
					else
					{
						if (orr.lower_bound > res -> lower_bound) res -> lower_bound = orr.lower_bound;
						if (res -> lower_bound >= res -> len)
						{
							res -> optimal = true;
							res -> lower_bound = res -> len;
							set_algorithm (res , "two-phase (proven optimal by ida-star-pdb)");
						}
						else if (!atomic_load (&ctl -> cancel))
						{
							res -> timed_out = true;
						}
					}
				}
			}
		}
	}
	finish:
	if (res -> len > 0)
	{
		Cubie check = *cube;
		cubie_do_moves (&check , res -> moves , (size_t) res -> len);
		if (!cubie_is_solved (&check))
		{
			atomic_store (&ctl -> stage , STAGE_FINISHED);
			return RS_ERR_INTERNAL;
		}
	}
	res -> elapsed_ms = now_ms () - t0;
	if (res -> lower_bound > res -> len) res -> lower_bound = res -> len;
	atomic_store (&ctl -> lower_bound , res -> lower_bound);
	atomic_store (&ctl -> stage , STAGE_FINISHED);
	return RS_OK;
}
