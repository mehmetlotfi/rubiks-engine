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

#include "tablestore.h"
#include "version.h"
#include "errno.h"
#include "pthread.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "sys/stat.h"
#include "time.h"
#include "unistd.h"

struct TableStore
{
	char dir [512];
	PatternDb db;
	PdbStatus status;
	atomic_bool cancel;
	pthread_t thread;
	bool started;
	pthread_mutex_t lock;
	pthread_cond_t changed;
	bool finished;
};

static void make_dirs (const char * path)
{
	char tmp [512];
	snprintf (tmp , sizeof tmp , "%s" , path);
	for (char * p = tmp + 1; *p; p++)
	{
		if (*p == '/')
		{
			*p = '\0';
			mkdir (tmp , 0755);
			*p = '/';
		}
	}
	mkdir (tmp , 0755);
}

void tablestore_default_dir (char * out , size_t n)
{
	const char * xdg = getenv ("XDG_CACHE_HOME");
	const char * home = getenv ("HOME");
	if (xdg != NULL && xdg [0] == '/') snprintf (out , n , "%s/" PROGRAM_NAME , xdg);
	else if (home != NULL && home [0] == '/') snprintf (out , n , "%s/.cache/" PROGRAM_NAME , home);
	else snprintf (out , n , "/tmp/" PROGRAM_NAME "-cache");
}

TableStore * tablestore_create (const char * cache_dir)
{
	TableStore * ts = calloc (1 , sizeof (*ts));
	if (ts == NULL) return NULL;
	if (cache_dir != NULL && cache_dir [0] != '\0') snprintf (ts -> dir , sizeof ts -> dir , "%s" , cache_dir);
	else tablestore_default_dir (ts -> dir , sizeof ts -> dir);
	pdb_init_status (&ts -> status);
	atomic_init (&ts -> cancel , false);
	pthread_mutex_init (&ts -> lock , NULL);
	pthread_cond_init (&ts -> changed , NULL);
	return ts;
}

static void * build_thread (void * arg)
{
	TableStore * ts = arg;
	char err [200];
	make_dirs (ts -> dir);
	pdb_prepare (&ts -> db , ts -> dir , &ts -> status , &ts -> cancel , err , sizeof err);
	pthread_mutex_lock (&ts -> lock);
	ts -> finished = true;
	pthread_cond_broadcast (&ts -> changed);
	pthread_mutex_unlock (&ts -> lock);
	return NULL;
}

Result tablestore_start (TableStore * ts)
{
	Result rc = RS_OK;
	pthread_mutex_lock (&ts -> lock);
	if (!ts -> started)
	{
		if (pthread_create (&ts -> thread , NULL , build_thread , ts) == 0) ts -> started = true;
		else rc = RS_ERR_THREAD;
	}
	pthread_mutex_unlock (&ts -> lock);
	return rc;
}

const PatternDb * tablestore_get (TableStore * ts)
{
	return atomic_load (&ts -> status.state) == PDB_READY ? &ts -> db : NULL;
}

const PatternDb * tablestore_wait (TableStore * ts , double timeout_ms , atomic_bool *cancel)
{
	if (tablestore_start (ts) != RS_OK) return NULL;
	struct timespec t0;
	clock_gettime (CLOCK_MONOTONIC , &t0);
	double start = (double) t0.tv_sec * 1000.0 + (double) t0.tv_nsec / 1e6;
	pthread_mutex_lock (&ts -> lock);
	while (!ts -> finished)
	{
		struct timespec now;
		clock_gettime (CLOCK_MONOTONIC , &now);
		double el = (double) now.tv_sec * 1000.0 + (double) now.tv_nsec / 1e6 - start;
		if ((timeout_ms > 0 && el >= timeout_ms) || (cancel != NULL && atomic_load (cancel))) break;
		struct timespec until;
		clock_gettime (CLOCK_REALTIME , &until);
		until.tv_nsec += 50 * 1000000L;
		if (until.tv_nsec >= 1000000000L)
		{
			until.tv_sec++;
			until.tv_nsec -= 1000000000L;
		}
		pthread_cond_timedwait (&ts -> changed , &ts -> lock , &until);
	}
	pthread_mutex_unlock (&ts -> lock);
	return tablestore_get (ts);
}

void tablestore_info (TableStore * ts , TableInfo * out)
{
	out -> state = atomic_load (&ts -> status.state);
	out -> step = atomic_load (&ts -> status.step);
	out -> depth = atomic_load (&ts -> status.depth);
	out -> from_cache = atomic_load (&ts -> status.from_cache);
	snprintf (out -> dir , sizeof out -> dir , "%s" , ts -> dir);
}

void tablestore_destroy (TableStore * ts)
{
	if (ts == NULL) return;
	atomic_store (&ts -> cancel , true);
	if (ts -> started) pthread_join (ts -> thread , NULL);
	if (atomic_load (&ts -> status.state) == PDB_READY) pdb_free (&ts -> db);
	pthread_mutex_destroy (&ts -> lock);
	pthread_cond_destroy (&ts -> changed);
	free (ts);
}
