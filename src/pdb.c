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

#include "pdb.h"
#include "version.h"
#include "coord.h"
#include "tables.h"
#include "errno.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "unistd.h"

#define PDB_MAGIC      "RBXPDB01"
#define PDB_FILE_NAME  PROGRAM_NAME "-pdb-v1.bin"
#define UNSEEN         15u

static uint8_t eg_slot [N_MOVES] [N_EDGES];
static uint8_t eg_flip [N_MOVES] [N_EDGES];
static bool eg_ready = false;

static void eg_init (void)
{
	if (eg_ready) return;
	cubie_init ();
	for (int m = 0; m < N_MOVES; m++)
	{
		const Cubie * mv = cubie_move ((Move) m);
		for (int i = 0; i < N_EDGES; i++)
		{
			eg_slot [m] [mv -> ep [i]] = (uint8_t) i;
			eg_flip [m] [mv -> ep [i]] = mv -> eo [i];
		}
	}
	eg_ready = true;
}

void edgegroup_from_cubie (const Cubie * c , int first_piece , EdgeGroup * g)
{
	eg_init ();
	for (int slot = 0; slot < N_EDGES; slot++)
	{
		int piece = c -> ep [slot] - first_piece;
		if (piece >= 0 && piece < 6)
		{
			g -> pos [piece] = (uint8_t) slot;
			g -> ori [piece] = c -> eo [slot];
		}
	}
}

void edgegroup_move (const EdgeGroup * in , Move m , EdgeGroup * out)
{
	for (int i = 0; i < 6; i++)
	{
		out -> pos [i] = eg_slot [m] [in -> pos [i]];
		out -> ori [i] = (uint8_t)(in -> ori [i] ^ eg_flip [m] [in -> pos [i]]);
	}
}

uint32_t edgegroup_index (const EdgeGroup * g)
{
	uint32_t r = 0 , used = 0 , flips = 0;
	for (int i = 0; i < 6; i++)
	{
		uint32_t p = g -> pos [i];
		uint32_t below = (uint32_t) __builtin_popcount (used & ((1u << p) - 1u));
		r = r * (uint32_t)(12 - i) + (p - below);
		used |= 1u << p;
		flips |= (uint32_t) g -> ori [i] << i;
	}
	return r * 64u + flips;
}

static void edgegroup_from_index (uint32_t idx , EdgeGroup * g)
{
	uint32_t flips = idx & 63u , r = idx >> 6;
	uint32_t digit [6];
	for (int i = 5; i >= 0; i--)
	{
		digit [i] = r % (uint32_t)(12 - i);
		r /= (uint32_t)(12 - i);
	}
	uint32_t used = 0;
	for (int i = 0; i < 6; i++)
	{
		uint32_t skip = digit [i] , p = 0;
		for (;; p++)
		{
			if (used & (1u << p)) continue;
			if (skip-- == 0) break;
		}
		g -> pos [i] = (uint8_t) p;
		g -> ori [i] = (uint8_t)((flips >> i) & 1u);
		used |= 1u << p;
	}
}

static inline void pdb_set (uint8_t * t , uint32_t i , unsigned v)
{
	unsigned sh = (i & 1u) << 2;
	t [i >> 1] = (uint8_t)((t [i >> 1] & ~ (15u << sh)) | (v << sh));
}

typedef void (*ExpandFn)(uint32_t idx , uint32_t children [N_MOVES]);

static void expand_corner (uint32_t idx , uint32_t children [N_MOVES])
{
	int cp = (int)(idx / 2187u) , tw = (int)(idx % 2187u);
	for (int m = 0; m < N_MOVES; m++)
		children [m] = corner_index (TABLES -> cperm_mt [cp] [m] , TABLES -> twist_mt [tw] [m]);
}

static void expand_edge (uint32_t idx , uint32_t children [N_MOVES])
{
	EdgeGroup g , h;
	edgegroup_from_index (idx , &g);
	for (int m = 0; m < N_MOVES; m++)
	{
		edgegroup_move (&g , (Move) m , &h);
		children [m] = edgegroup_index (&h);
	}
}

static Result bfs (uint8_t * table , uint32_t states , uint32_t start , ExpandFn expand ,
PdbStatus * st , atomic_bool *cancel)
{
	memset (table , 0xFF , ((size_t) states + 1) / 2);
	pdb_set (table , start , 0);
	for (unsigned depth = 0; depth < UNSEEN - 1; depth++)
	{
		if (st != NULL) atomic_store (&st -> depth , (int) depth);
		uint64_t added = 0;
		for (uint32_t i = 0; i < states; i++)
		{
			if ((i & 0xFFFFFu) == 0 && cancel != NULL && atomic_load (cancel)) return RS_ERR_CANCELLED;
			if (pdb_get (table , i) != depth) continue;
			uint32_t ch [N_MOVES];
			expand (i , ch);
			for (int m = 0; m < N_MOVES; m++)
			{
				if (pdb_get (table , ch [m]) == UNSEEN)
				{
					pdb_set (table , ch [m] , depth + 1);
					added++;
				}
			}
		}
		if (added == 0) return RS_OK;
	}
	return RS_ERR_INTERNAL;
}

static uint64_t checksum (const uint8_t * p , size_t n)
{
	uint64_t h = 1469598103934665603ULL;
	size_t i = 0;
	for (; i + 8 <= n; i += 8)
	{
		uint64_t w;
		memcpy (&w , p + i , 8);
		h = (h ^ w) * 1099511628211ULL;
		h ^= h >> 29;
	}
	for (; i < n; i++) h = (h ^ p [i]) * 1099511628211ULL;
	return h;
}

static size_t bytes_of (uint32_t states)
{
	return ((size_t) states + 1) / 2;
}

typedef struct
{
	char magic [8];
	uint64_t sum [3];
} CacheHeader;

static void cache_path (const char * dir , char * out , size_t n)
{
	snprintf (out , n , "%s/%s" , dir , PDB_FILE_NAME);
}

static bool cache_load (PatternDb * db , const char * dir)
{
	char path [1024];
	cache_path (dir , path , sizeof path);
	FILE * f = fopen (path , "rb");
	if (f == NULL) return false;
	CacheHeader h;
	bool ok = fread (&h , sizeof h , 1 , f) == 1 && memcmp (h.magic , PDB_MAGIC , 8) == 0 &&
	fread (db -> corner , 1 , bytes_of (PDB_CORNER_STATES) , f) == bytes_of (PDB_CORNER_STATES) &&
	fread (db -> edge_a , 1 , bytes_of (PDB_EDGE_STATES) , f) == bytes_of (PDB_EDGE_STATES) &&
	fread (db -> edge_b , 1 , bytes_of (PDB_EDGE_STATES) , f) == bytes_of (PDB_EDGE_STATES);
	fclose (f);
	return ok && checksum (db -> corner , bytes_of (PDB_CORNER_STATES)) == h.sum [0] &&
	checksum (db -> edge_a , bytes_of (PDB_EDGE_STATES)) == h.sum [1] &&
	checksum (db -> edge_b , bytes_of (PDB_EDGE_STATES)) == h.sum [2];
}

static bool cache_save (const PatternDb * db , const char * dir)
{
	char path [1024] , tmp [1100];
	cache_path (dir , path , sizeof path);
	snprintf (tmp , sizeof tmp , "%s.tmp%d" , path , (int) getpid ());
	FILE * f = fopen (tmp , "wb");
	if (f == NULL) return false;
	CacheHeader h;
	memcpy (h.magic , PDB_MAGIC , 8);
	h.sum [0] = checksum (db -> corner , bytes_of (PDB_CORNER_STATES));
	h.sum [1] = checksum (db -> edge_a , bytes_of (PDB_EDGE_STATES));
	h.sum [2] = checksum (db -> edge_b , bytes_of (PDB_EDGE_STATES));
	bool ok = fwrite (&h , sizeof h , 1 , f) == 1 &&
	fwrite (db -> corner , 1 , bytes_of (PDB_CORNER_STATES) , f) == bytes_of (PDB_CORNER_STATES) &&
	fwrite (db -> edge_a , 1 , bytes_of (PDB_EDGE_STATES) , f) == bytes_of (PDB_EDGE_STATES) &&
	fwrite (db -> edge_b , 1 , bytes_of (PDB_EDGE_STATES) , f) == bytes_of (PDB_EDGE_STATES);
	ok = (fclose (f) == 0) && ok;
	if (ok) ok = rename (tmp , path) == 0;
	if (!ok) unlink (tmp);
	return ok;
}

void pdb_init_status (PdbStatus * s)
{
	atomic_init (&s -> state , PDB_IDLE);
	atomic_init (&s -> step , 0);
	atomic_init (&s -> depth , 0);
	atomic_init (&s -> from_cache , false);
}

void pdb_free (PatternDb * db)
{
	free (db -> corner);
	free (db -> edge_a);
	free (db -> edge_b);
	db -> corner = db -> edge_a = db -> edge_b = NULL;
}

static void set_err (char * err , size_t n , const char * msg)
{
	if (err != NULL && n > 0) snprintf (err , n , "%s" , msg);
}

Result pdb_prepare (PatternDb * db , const char * cache_dir , PdbStatus * st ,
atomic_bool *cancel , char * err , size_t err_size)
{
	eg_init ();
	db -> corner = malloc (bytes_of (PDB_CORNER_STATES));
	db -> edge_a = malloc (bytes_of (PDB_EDGE_STATES));
	db -> edge_b = malloc (bytes_of (PDB_EDGE_STATES));
	if (!db -> corner || !db -> edge_a || !db -> edge_b)
	{
		pdb_free (db);
		if (st) atomic_store (&st -> state , PDB_FAILED);
		set_err (err , err_size , "not enough memory for the pattern databases (needs about 90 MB)");
		return RS_ERR_MEMORY;
	}
	if (cache_dir != NULL)
	{
		if (st) atomic_store (&st -> state , PDB_LOADING);
		if (cache_load (db , cache_dir))
		{
			if (st)
			{
				atomic_store (&st -> from_cache , true);
				atomic_store (&st -> state , PDB_READY);
			}
			return RS_OK;
		}
	}
	if (st) atomic_store (&st -> state , PDB_BUILDING);
	Cubie solved;
	cubie_identity (&solved);
	EdgeGroup ga , gb;
	edgegroup_from_cubie (&solved , 0 , &ga);
	edgegroup_from_cubie (&solved , 6 , &gb);
	Result rc;
	if (st) atomic_store (&st -> step , 1);
	rc = bfs (db -> corner , PDB_CORNER_STATES , 0 , expand_corner , st , cancel);
	if (rc == RS_OK)
	{
		if (st) atomic_store (&st -> step , 2);
		rc = bfs (db -> edge_a , PDB_EDGE_STATES , edgegroup_index (&ga) , expand_edge , st , cancel);
	}
	if (rc == RS_OK)
	{
		if (st) atomic_store (&st -> step , 3);
		rc = bfs (db -> edge_b , PDB_EDGE_STATES , edgegroup_index (&gb) , expand_edge , st , cancel);
	}
	if (rc != RS_OK)
	{
		pdb_free (db);
		if (st) atomic_store (&st -> state , PDB_FAILED);
		set_err (err , err_size , rc == RS_ERR_CANCELLED ? "table build cancelled" : "table build failed");
		return rc;
	}
	if (cache_dir != NULL) cache_save (db , cache_dir);
	if (st) atomic_store (&st -> state , PDB_READY);
	return RS_OK;
}

void pdb_histogram (const uint8_t * table , uint32_t states , uint64_t hist [16])
{
	memset (hist , 0 , 16 * sizeof (uint64_t));
	for (uint32_t i = 0; i < states; i++) hist [pdb_get (table , i)]++;
}
