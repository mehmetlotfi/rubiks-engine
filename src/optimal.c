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

#include "optimal.h"
#include "coord.h"
#include "tables.h"
#include "pthread.h"
#include "signal.h"
#include "stdlib.h"
#include "string.h"
#include "sys/mman.h"
#include "sys/wait.h"
#include "time.h"
#include "unistd.h"

#define SPLIT_LEVELS     3
#define CHECK_INTERVAL   0xFFFF
#define PARALLEL_MIN_DEPTH 9
#define PROCESS_MIN_DEPTH  11

typedef struct
{
	uint16_t cp , tw , fl , sl;
	uint8_t uc , ua , ub;
	EdgeGroup ga , gb;
} Node;

typedef struct
{
	const OptimalParams * p;
	SearchControl * ctl;
	double t_begin;
	uint32_t solved_a , solved_b;
	struct Core * c;
	bool core_mapped;
	bool in_child;
	pid_t parent_pid;
	struct Item * items;
	int n_items;
	int depth;
} Shared;

typedef struct Core
{
	atomic_bool found;
	atomic_bool stop;
	atomic_bool timed_out;
	atomic_flag lock;
	atomic_int next_item;
	atomic_ullong nodes;
	int solution_len;
	Move solution [MAX_SOLUTION];
} Core;

typedef struct Item
{
	Move path [SPLIT_LEVELS];
	int len;
	Node node;
} Item;

typedef struct
{
	Shared * sh;
	Move path [MAX_SOLUTION];
	uint64_t nodes;
	uint64_t flushed;
} Worker;

static bool move_allowed_after (int next_face , int last_face)
{
	if (last_face < 0) return true;
	if (next_face == last_face) return false;
	if (next_face % 3 == last_face % 3 && next_face < last_face) return false;
	return true;
}

static void node_from_cubie (const Cubie * c , Node * n)
{
	n -> cp = (uint16_t) coord_cperm (c);
	n -> tw = (uint16_t) coord_twist (c);
	n -> fl = (uint16_t) coord_flip (c);
	n -> sl = (uint16_t) coord_slice (c);
	edgegroup_from_cubie (c , 0 , &n -> ga);
	edgegroup_from_cubie (c , 6 , &n -> gb);
	n -> uc = n -> ua = n -> ub = 0;
}

static void node_exact_bounds (const PatternDb * db , Node * n)
{
	n -> uc = (uint8_t) pdb_get (db -> corner , corner_index (n -> cp , n -> tw));
	n -> ua = (uint8_t) pdb_get (db -> edge_a , edgegroup_index (&n -> ga));
	n -> ub = (uint8_t) pdb_get (db -> edge_b , edgegroup_index (&n -> gb));
}

static int node_bound (const OptimalParams * p , const Node * n)
{
	int h = phase1_bound (TABLES , n -> tw , n -> fl , n -> sl);
	if (p -> db != NULL)
	{
		int a = (int) pdb_get (p -> db -> corner , corner_index (n -> cp , n -> tw));
		int b = (int) pdb_get (p -> db -> edge_a , edgegroup_index (&n -> ga));
		int c = (int) pdb_get (p -> db -> edge_b , edgegroup_index (&n -> gb));
		if (a > h) h = a;
		if (b > h) h = b;
		if (c > h) h = c;
	}
	return h;
}

static inline bool child_ok (const Shared * sh , const Node * s , Move m , int rem , Node * c)
{
	const Tables * t = TABLES;
	const PatternDb * db = sh -> p -> db;
	c -> cp = t -> cperm_mt [s -> cp] [m];
	c -> tw = t -> twist_mt [s -> tw] [m];
	c -> fl = t -> flip_mt [s -> fl] [m];
	c -> sl = t -> slice_mt [s -> sl] [m];
	if (phase1_bound (t , c -> tw , c -> fl , c -> sl) > rem) return false;
	if (db == NULL)
	{
		edgegroup_move (&s -> ga , m , &c -> ga);
		edgegroup_move (&s -> gb , m , &c -> gb);
		return true;
	}
	if (s -> uc + 1 > rem)
	{
		int h = (int) pdb_get (db -> corner , corner_index (c -> cp , c -> tw));
		if (h > rem) return false;
		c -> uc = (uint8_t) h;
	}
	else
	{
		c -> uc = (uint8_t)(s -> uc + 1);
	}
	edgegroup_move (&s -> ga , m , &c -> ga);
	if (s -> ua + 1 > rem)
	{
		int h = (int) pdb_get (db -> edge_a , edgegroup_index (&c -> ga));
		if (h > rem) return false;
		c -> ua = (uint8_t) h;
	}
	else
	{
		c -> ua = (uint8_t)(s -> ua + 1);
	}
	edgegroup_move (&s -> gb , m , &c -> gb);
	if (s -> ub + 1 > rem)
	{
		int h = (int) pdb_get (db -> edge_b , edgegroup_index (&c -> gb));
		if (h > rem) return false;
		c -> ub = (uint8_t) h;
	}
	else
	{
		c -> ub = (uint8_t)(s -> ub + 1);
	}
	return true;
}

static bool node_is_solved (const Shared * sh , const Node * n)
{
	return n -> cp == 0 && n -> tw == 0 && n -> fl == 0 && n -> sl == 0 &&
	edgegroup_index (&n -> ga) == sh -> solved_a &&
	edgegroup_index (&n -> gb) == sh -> solved_b;
}

static void housekeeping (Worker * w)
{
	Shared * sh = w -> sh;
	if (!sh -> in_child)
	{
		atomic_fetch_add (&sh -> ctl -> nodes , w -> nodes - w -> flushed);
		if (atomic_load (&sh -> ctl -> cancel)) atomic_store (&sh -> c -> stop , true);
	}
	else if (getppid () != sh -> parent_pid)
	{
		atomic_store (&sh -> c -> stop , true);
	}
	atomic_fetch_add (&sh -> c -> nodes , w -> nodes - w -> flushed);
	w -> flushed = w -> nodes;
	if (sh -> p -> time_limit_ms > 0 && now_ms () - sh -> t_begin >= sh -> p -> time_limit_ms)
	{
		atomic_store (&sh -> c -> timed_out , true);
		atomic_store (&sh -> c -> stop , true);
	}
}

static bool dfs (Worker * w , int depth , int remaining , const Node * s , int last_face)
{
	Shared * sh = w -> sh;
	if (remaining == 0) return node_is_solved (sh , s);
	for (int m = 0; m < N_MOVES; m++)
	{
		if (!move_allowed_after (MOVE_FACE (m) , last_face)) continue;
		Node c;
		if (!child_ok (sh , s , (Move) m , remaining - 1 , &c)) continue;
		w -> path [depth] = (Move) m;
		if ((++w -> nodes & CHECK_INTERVAL) == 0)
		{
			housekeeping (w);
		}
		if (atomic_load_explicit (&sh -> c -> stop , memory_order_relaxed)) return false;
		if (dfs (w , depth + 1 , remaining - 1 , &c , MOVE_FACE (m))) return true;
	}
	return false;
}

static void report_solution (Worker * w , int len)
{
	Shared * sh = w -> sh;
	while (atomic_flag_test_and_set (&sh -> c -> lock))
	{
	}
	if (!atomic_load (&sh -> c -> found))
	{
		memcpy (sh -> c -> solution , w -> path , (size_t) len);
		sh -> c -> solution_len = len;
		atomic_store (&sh -> c -> found , true);
		atomic_store (&sh -> c -> stop , true);
	}
	atomic_flag_clear (&sh -> c -> lock);
}

static void * worker_main (void * arg)
{
	Worker * w = arg;
	Shared * sh = w -> sh;
	for (;;)
	{
		int i = atomic_fetch_add (&sh -> c -> next_item , 1);
		if (i >= sh -> n_items || atomic_load (&sh -> c -> stop)) break;
		const Item * it = &sh -> items [i];
		memcpy (w -> path , it -> path , (size_t) it -> len);
		int last_face = it -> len > 0 ? MOVE_FACE (it -> path [it -> len - 1]) : -1;
		if (dfs (w , it -> len , sh -> depth - it -> len , &it -> node , last_face))
			report_solution (w , sh -> depth);
	}
	housekeeping (w);
	return NULL;
}

static int items_rec (const Shared * sh , const Node * node , int depth , int len , Move * path ,
int levels , Item * items , int n)
{
	if (len == levels)
	{
		memcpy (items [n].path , path , (size_t) len);
		items [n].len = len;
		items [n].node = *node;
		return n + 1;
	}
	int last_face = len > 0 ? MOVE_FACE (path [len - 1]) : -1;
	for (int m = 0; m < N_MOVES; m++)
	{
		if (!move_allowed_after (MOVE_FACE (m) , last_face)) continue;
		Node c;
		if (!child_ok (sh , node , (Move) m , depth - len - 1 , &c)) continue;
		path [len] = (Move) m;
		n = items_rec (sh , &c , depth , len + 1 , path , levels , items , n);
	}
	return n;
}

static int build_items (const Shared * sh , const Node * root , int depth , Item ** out)
{
	int want = sh -> p -> threads > 2 ? SPLIT_LEVELS : 2;
	int levels = depth < want ? depth : want;
	Item * items = malloc (sizeof (Item) * (size_t)(N_MOVES * N_MOVES * N_MOVES + 1));
	if (items == NULL) return -1;
	Move path [SPLIT_LEVELS];
	int n = items_rec (sh , root , depth , 0 , path , levels , items , 0);
	*out = items;
	return n;
}

static Result run_threads (Shared * sh , int threads)
{
	if (threads < 1) threads = 1;
	if (threads > sh -> n_items) threads = sh -> n_items;
	Worker * workers = calloc ((size_t) threads , sizeof (Worker));
	pthread_t * tids = calloc ((size_t) threads , sizeof (pthread_t));
	if (workers == NULL || tids == NULL)
	{
		free (workers);
		free (tids);
		return RS_ERR_MEMORY;
	}
	for (int i = 0; i < threads; i++) workers [i].sh = sh;
	int started = 0;
	for (int i = 1; i < threads; i++)
		if (pthread_create (&tids [i] , NULL , worker_main , &workers [i]) == 0) started = i;
		else break;
	worker_main (&workers [0]);
	for (int i = 1; i <= started; i++) pthread_join (tids [i] , NULL);
	free (workers);
	free (tids);
	return RS_OK;
}

static bool run_processes (Shared * sh , int procs , int tpp)
{
	pid_t * pids = calloc ((size_t) procs , sizeof (pid_t));
	if (pids == NULL) return false;
	sh -> parent_pid = getpid ();
	int started = 0;
	for (int i = 0; i < procs; i++)
	{
		pid_t pid = fork ();
		if (pid < 0) break;
		if (pid == 0)
		{
			sh -> in_child = true;
			(void) run_threads (sh , tpp);
			_exit (0);
		}
		pids [started++] = pid;
	}
	if (started == 0)
	{
		free (pids);
		return false;
	}
	bool failed = started < procs && false;
	int alive = started;
	unsigned long long last_nodes = 0;
	while (alive > 0)
	{
		struct timespec ts = { 0 , 2 * 1000 * 1000 };
		nanosleep (&ts , NULL);
		if (atomic_load (&sh -> ctl -> cancel)) atomic_store (&sh -> c -> stop , true);
		unsigned long long n = atomic_load (&sh -> c -> nodes);
		atomic_fetch_add (&sh -> ctl -> nodes , n - last_nodes);
		last_nodes = n;
		for (int i = 0; i < started; i++)
		{
			if (pids [i] == 0) continue;
			int st = 0;
			pid_t r = waitpid (pids [i] , &st , WNOHANG);
			if (r == pids [i])
			{
				pids [i] = 0;
				alive--;
				if (! (WIFEXITED (st) && WEXITSTATUS (st) == 0)) failed = true;
			}
		}
	}
	unsigned long long n = atomic_load (&sh -> c -> nodes);
	atomic_fetch_add (&sh -> ctl -> nodes , n - last_nodes);
	free (pids);
	return !failed;
}

static Result run_iteration (Shared * sh , const Node * root , int depth)
{
	sh -> depth = depth;
	atomic_store (&sh -> c -> next_item , 0);
	sh -> n_items = build_items (sh , root , depth , &sh -> items);
	if (sh -> n_items < 0) return RS_ERR_MEMORY;
	if (sh -> n_items == 0)
	{
		free (sh -> items);
		sh -> items = NULL;
		return RS_OK;
	}
	int threads = sh -> p -> threads > 0 ? sh -> p -> threads : 1;
	if (depth < PARALLEL_MIN_DEPTH || sh -> n_items < 2) threads = 1;
	int procs = sh -> p -> processes > 1 ? sh -> p -> processes : 1;
	Result rc = RS_OK;
	bool done = false;
	if (procs > 1 && sh -> core_mapped && depth >= PROCESS_MIN_DEPTH && sh -> n_items >= procs * 2 && threads > 1)
	{
		int tpp = (threads + procs - 1) / procs;
		if (run_processes (sh , procs , tpp)) done = true;
		else if (atomic_load (&sh -> c -> found) || atomic_load (&sh -> c -> stop)) done = true;
		else atomic_store (&sh -> c -> next_item , 0);
	}
	if (!done) rc = run_threads (sh , threads);
	free (sh -> items);
	sh -> items = NULL;
	return rc;
}

int optimal_root_bound (const PatternDb * db , const Cubie * cube)
{
	Node n;
	OptimalParams p = { .db = db , .max_depth = 20 , .threads = 1 };
	node_from_cubie (cube , &n);
	if (db != NULL) node_exact_bounds (db , &n);
	return node_bound (&p , &n);
}

Result optimal_search (const Cubie * cube , const OptimalParams * params ,
SearchControl * ctl , OptimalResult * out)
{
	if (cube == NULL || params == NULL || ctl == NULL || out == NULL) return RS_ERR_ARG;
	if (cubie_verify (cube) != CUBIE_OK) return RS_ERR_ARG;
	Shared * sh = calloc (1 , sizeof (*sh));
	if (sh == NULL) return RS_ERR_MEMORY;
	sh -> p = params;
	sh -> ctl = ctl;
	sh -> t_begin = now_ms ();
	void * mem = mmap (NULL , sizeof (Core) , PROT_READ | PROT_WRITE , MAP_SHARED | MAP_ANONYMOUS , -1 , 0);
	if (mem != MAP_FAILED)
	{
		sh -> c = mem;
		sh -> core_mapped = true;
	}
	else
	{
		sh -> c = calloc (1 , sizeof (Core));
		sh -> core_mapped = false;
	}
	if (sh -> c == NULL)
	{
		free (sh);
		return RS_ERR_MEMORY;
	}
	atomic_init (&sh -> c -> found , false);
	atomic_init (&sh -> c -> stop , false);
	atomic_init (&sh -> c -> timed_out , false);
	atomic_init (&sh -> c -> next_item , 0);
	atomic_init (&sh -> c -> nodes , 0);
	atomic_flag_clear (&sh -> c -> lock);
	Cubie id;
	cubie_identity (&id);
	Node solved_node , root;
	node_from_cubie (&id , &solved_node);
	sh -> solved_a = edgegroup_index (&solved_node.ga);
	sh -> solved_b = edgegroup_index (&solved_node.gb);
	node_from_cubie (cube , &root);
	if (params -> db != NULL) node_exact_bounds (params -> db , &root);
	memset (out , 0 , sizeof (*out));
	int h0 = node_bound (params , &root);
	int depth = h0 > params -> start_depth ? h0 : params -> start_depth;
	atomic_store (&ctl -> lower_bound , depth);
	Result rc = RS_OK;
	for (; depth <= params -> max_depth && depth <= GODS_NUMBER; depth++)
	{
		rc = run_iteration (sh , &root , depth);
		if (rc != RS_OK) break;
		if (atomic_load (&sh -> c -> found)) break;
		if (atomic_load (&sh -> c -> stop)) break;
		atomic_store (&ctl -> lower_bound , depth + 1);
		out -> lower_bound = depth + 1;
	}
	out -> found = atomic_load (&sh -> c -> found);
	if (out -> found)
	{
		out -> len = sh -> c -> solution_len;
		memcpy (out -> moves , sh -> c -> solution , (size_t) out -> len);
		out -> lower_bound = out -> len;
	}
	else
	{
		out -> lower_bound = (int) atomic_load (&ctl -> lower_bound);
	}
	out -> nodes = atomic_load (&sh -> c -> nodes);
	if (sh -> core_mapped) munmap (sh -> c , sizeof (Core));
	else free (sh -> c);
	free (sh);
	return rc;
}
