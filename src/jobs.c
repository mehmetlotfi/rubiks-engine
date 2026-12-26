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

#include "jobs.h"
#include "facelet.h"
#include "threadpool.h"
#include "pthread.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "time.h"

typedef struct Job
{
	char id [JOB_ID_LEN + 1];
	JobStatus status;
	Cubie cube;
	char start_cube [N_FACELETS + 1];
	int level;
	double time_limit_ms;
	SearchControl ctl;
	bool has_result;
	SolveResult result;
	char error [160];
	size_t position;
	double t_created , t_started , t_finished;
	bool remove_when_done;
	struct JobStore * store;
} Job;

struct JobStore
{
	JobStoreConfig cfg;
	TableStore * tables;
	ThreadPool pool;
	pthread_mutex_t lock;
	pthread_cond_t changed;
	Job ** jobs;
	size_t count;
	bool closing;
	uint64_t rng;
};

const char * job_status_name (JobStatus s)
{
	switch (s)
	{
		case JOB_QUEUED: return "queued";
		case JOB_RUNNING: return "running";
		case JOB_DONE: return "done";
		case JOB_FAILED: return "failed";
		case JOB_CANCELLED: return "cancelled";
	}
	return "unknown";
}

static bool is_active (const Job * j)
{
	return j -> status == JOB_QUEUED || j -> status == JOB_RUNNING;
}

static Job * find (JobStore * js , const char * id)
{
	for (size_t i = 0; i < js -> count; i++)
		if (strcmp (js -> jobs [i] -> id , id) == 0) return js -> jobs [i];
	return NULL;
}

static void drop_index (JobStore * js , size_t i)
{
	free (js -> jobs [i]);
	js -> jobs [i] = js -> jobs [--js -> count];
}

static void snapshot (const Job * j , JobInfo * out)
{
	memset (out , 0 , sizeof (*out));
	memcpy (out -> id , j -> id , sizeof out -> id);
	out -> status = j -> status;
	out -> level = j -> level;
	out -> time_limit_ms = j -> time_limit_ms;
	memcpy (out -> start_cube , j -> start_cube , sizeof out -> start_cube);
	out -> has_result = j -> has_result;
	if (j -> has_result) out -> result = j -> result;
	memcpy (out -> error , j -> error , sizeof out -> error);
	out -> position = j -> position;
	out -> stage = atomic_load (&j -> ctl.stage);
	out -> best_len = atomic_load (&j -> ctl.best_len);
	out -> lower_bound = atomic_load (&j -> ctl.lower_bound);
	out -> nodes = atomic_load (&j -> ctl.nodes);
	double now = now_ms ();
	out -> age_ms = now - j -> t_created;
	if (j -> t_finished > 0) out -> run_ms = j -> t_finished - j -> t_started;
	else if (j -> t_started > 0) out -> run_ms = now - j -> t_started;
}

static bool make_room (JobStore * js)
{
	double now = now_ms ();
	for (size_t i = 0; i < js -> count;)
	{
		Job * j = js -> jobs [i];
		if (!is_active (j) && now - j -> t_finished > js -> cfg.keep_finished_ms) drop_index (js , i);
		else i++;
	}
	if (js -> count < js -> cfg.max_jobs) return true;
	size_t oldest = js -> count;
	for (size_t i = 0; i < js -> count; i++)
		if (!is_active (js -> jobs [i]) &&
		(oldest == js -> count || js -> jobs [i] -> t_finished < js -> jobs [oldest] -> t_finished)) oldest = i;
	if (oldest == js -> count) return false;
	drop_index (js , oldest);
	return true;
}

static void make_id (JobStore * js , char id [JOB_ID_LEN + 1])
{
	static const char hex [] = "0123456789abcdef";
	for (;;)
	{
		uint64_t r = rng_next (&js -> rng);
		for (int i = 0; i < JOB_ID_LEN; i++)
		{
			id [i] = hex [r & 15];
			r >>= 4;
			if (i == 7) r = rng_next (&js -> rng);
		}
		id [JOB_ID_LEN] = '\0';
		if (find (js , id) == NULL) return;
	}
}

static void * run_job (void * arg)
{
	Job * job = arg;
	JobStore * js = job -> store;
	pthread_mutex_lock (&js -> lock);
	bool skip = js -> closing || job -> status == JOB_CANCELLED || atomic_load (&job -> ctl.cancel);
	if (!skip)
	{
		job -> status = JOB_RUNNING;
		job -> t_started = now_ms ();
	}
	pthread_mutex_unlock (&js -> lock);
	SolveResult res;
	Result rc = RS_ERR_CANCELLED;
	if (!skip)
	{
		SolveOptions opt;
		opt.level = job -> level;
		opt.time_limit_ms = job -> time_limit_ms;
		double wanted = opt.time_limit_ms > 0 ? opt.time_limit_ms : level_default_time_ms (job -> level);
		if (js -> cfg.max_time_ms > 0 && wanted > js -> cfg.max_time_ms) opt.time_limit_ms = js -> cfg.max_time_ms;
		opt.threads = js -> cfg.search_threads;
		opt.processes = js -> cfg.search_processes;
		opt.store = js -> tables;
		rc = solve_cube (&job -> cube , &opt , &job -> ctl , &res);
	}
	pthread_mutex_lock (&js -> lock);
	if (job -> t_started == 0) job -> t_started = now_ms ();
	job -> t_finished = now_ms ();
	if (rc == RS_OK)
	{
		job -> result = res;
		job -> has_result = true;
		job -> status = atomic_load (&job -> ctl.cancel) ? JOB_CANCELLED : JOB_DONE;
	}
	else if (rc == RS_ERR_CANCELLED)
	{
		job -> status = JOB_CANCELLED;
	}
	else
	{
		job -> status = JOB_FAILED;
		snprintf (job -> error , sizeof job -> error , "internal solver error (%d)" , (int) rc);
	}
	atomic_store (&job -> ctl.stage , STAGE_FINISHED);
	if (job -> remove_when_done)
	{
		for (size_t i = 0; i < js -> count; i++) if (js -> jobs [i] == job)
			{
				drop_index (js , i);
				break;
			}
	}
	pthread_cond_broadcast (&js -> changed);
	pthread_mutex_unlock (&js -> lock);
	return NULL;
}

JobStore * jobstore_create (const JobStoreConfig * cfg , TableStore * tables)
{
	JobStore * js = calloc (1 , sizeof (*js));
	if (js == NULL) return NULL;
	js -> cfg = *cfg;
	js -> tables = tables;
	js -> jobs = calloc (cfg -> max_jobs , sizeof (Job *));
	struct timespec ts;
	clock_gettime (CLOCK_REALTIME , &ts);
	js -> rng = (uint64_t) ts.tv_nsec * 6364136223846793005ULL + (uint64_t) ts.tv_sec + 1;
	pthread_mutex_init (&js -> lock , NULL);
	pthread_cond_init (&js -> changed , NULL);
	if (js -> jobs == NULL ||
	threadpool_create (&js -> pool , (size_t) cfg -> solver_threads , cfg -> queue_capacity < 4 ? 4 : cfg -> queue_capacity) != RS_OK)
	{
		free (js -> jobs);
		free (js);
		return NULL;
	}
	return js;
}

void jobstore_begin_shutdown (JobStore * js)
{
	pthread_mutex_lock (&js -> lock);
	js -> closing = true;
	for (size_t i = 0; i < js -> count; i++) atomic_store (&js -> jobs [i] -> ctl.cancel , true);
	pthread_cond_broadcast (&js -> changed);
	pthread_mutex_unlock (&js -> lock);
}

void jobstore_destroy (JobStore * js)
{
	if (js == NULL) return;
	jobstore_begin_shutdown (js);
	threadpool_destroy (&js -> pool);
	for (size_t i = 0; i < js -> count; i++) free (js -> jobs [i]);
	free (js -> jobs);
	pthread_mutex_destroy (&js -> lock);
	pthread_cond_destroy (&js -> changed);
	free (js);
}

Result jobstore_submit (JobStore * js , const Cubie * cube , int level ,
double time_limit_ms , char id_out [JOB_ID_LEN + 1])
{
	Job * job = calloc (1 , sizeof (*job));
	if (job == NULL) return RS_ERR_MEMORY;
	job -> store = js;
	job -> cube = *cube;
	job -> level = level;
	job -> time_limit_ms = time_limit_ms;
	facelet_from_cubie (cube , job -> start_cube);
	search_ctl_init (&job -> ctl);
	job -> status = JOB_QUEUED;
	job -> t_created = now_ms ();
	pthread_mutex_lock (&js -> lock);
	if (js -> closing || !make_room (js))
	{
		pthread_mutex_unlock (&js -> lock);
		free (job);
		return RS_ERR_BUSY;
	}
	make_id (js , job -> id);
	js -> jobs [js -> count++] = job;
	Result rc = threadpool_submit (&js -> pool , run_job , job);
	if (rc != RS_OK)
	{
		js -> count--;
		free (job);
		pthread_mutex_unlock (&js -> lock);
		return RS_ERR_BUSY;
	}
	memcpy (id_out , job -> id , JOB_ID_LEN + 1);
	pthread_mutex_unlock (&js -> lock);
	return RS_OK;
}

bool jobstore_get (JobStore * js , const char * id , JobInfo * out)
{
	pthread_mutex_lock (&js -> lock);
	Job * j = find (js , id);
	if (j != NULL) snapshot (j , out);
	pthread_mutex_unlock (&js -> lock);
	return j != NULL;
}

bool jobstore_wait (JobStore * js , const char * id , double timeout_ms , JobInfo * out)
{
	double start = now_ms ();
	pthread_mutex_lock (&js -> lock);
	Job * j = find (js , id);
	while (j != NULL && is_active (j) && !js -> closing)
	{
		if (timeout_ms > 0 && now_ms () - start >= timeout_ms) break;
		struct timespec until;
		clock_gettime (CLOCK_REALTIME , &until);
		until.tv_nsec += 100 * 1000000L;
		if (until.tv_nsec >= 1000000000L)
		{
			until.tv_sec++;
			until.tv_nsec -= 1000000000L;
		}
		pthread_cond_timedwait (&js -> changed , &js -> lock , &until);
		j = find (js , id);
	}
	if (j != NULL) snapshot (j , out);
	pthread_mutex_unlock (&js -> lock);
	return j != NULL;
}

Result jobstore_advance (JobStore * js , const char * id , size_t count ,
JobInfo * snap , size_t * from , size_t * to , bool * found)
{
	pthread_mutex_lock (&js -> lock);
	Job * j = find (js , id);
	*found = j != NULL;
	Result rc = RS_OK;
	if (j == NULL) rc = RS_ERR_ARG;
	else if (is_active (j) || !j -> has_result)
	{
		rc = RS_ERR_STATE;
		snapshot (j , snap);
	}
	else
	{
		size_t len = (size_t) j -> result.len;
		*from = j -> position;
		size_t end = *from + count;
		if (end > len || end < *from) end = len;
		j -> position = end;
		*to = end;
		snapshot (j , snap);
	}
	pthread_mutex_unlock (&js -> lock);
	return rc;
}

Result jobstore_seek (JobStore * js , const char * id , size_t position , JobInfo * snap , bool * found)
{
	pthread_mutex_lock (&js -> lock);
	Job * j = find (js , id);
	*found = j != NULL;
	Result rc = RS_OK;
	if (j == NULL) rc = RS_ERR_ARG;
	else if (is_active (j) || !j -> has_result)
	{
		rc = RS_ERR_STATE;
		snapshot (j , snap);
	}
	else if (position > (size_t) j -> result.len)
	{
		rc = RS_ERR_ARG;
		snapshot (j , snap);
	}
	else
	{
		j -> position = position;
		snapshot (j , snap);
	}
	pthread_mutex_unlock (&js -> lock);
	return rc;
}

bool jobstore_cancel (JobStore * js , const char * id)
{
	pthread_mutex_lock (&js -> lock);
	Job * j = find (js , id);
	if (j != NULL && is_active (j)) atomic_store (&j -> ctl.cancel , true);
	pthread_mutex_unlock (&js -> lock);
	return j != NULL;
}

bool jobstore_remove (JobStore * js , const char * id)
{
	pthread_mutex_lock (&js -> lock);
	Job * j = find (js , id);
	if (j != NULL)
	{
		if (is_active (j))
		{
			atomic_store (&j -> ctl.cancel , true);
			j -> remove_when_done = true;
		}
		else for (size_t i = 0; i < js -> count; i++) if (js -> jobs [i] == j)
				{
					drop_index (js , i);
					break;
				}
	}
	pthread_mutex_unlock (&js -> lock);
	return j != NULL;
}

size_t jobstore_list (JobStore * js , JobInfo * out , size_t cap)
{
	pthread_mutex_lock (&js -> lock);
	bool used [1] = { false };
	(void) used;
	size_t n = 0;
	double last = 1e300;
	while (n < cap)
	{
		Job * best = NULL;
		for (size_t i = 0; i < js -> count; i++)
			if (js -> jobs [i] -> t_created < last && (best == NULL || js -> jobs [i] -> t_created > best -> t_created))
				best = js -> jobs [i];
		if (best == NULL) break;
		snapshot (best , &out [n++]);
		last = best -> t_created;
	}
	pthread_mutex_unlock (&js -> lock);
	return n;
}

void jobstore_stats (JobStore * js , JobStats * out)
{
	memset (out , 0 , sizeof (*out));
	pthread_mutex_lock (&js -> lock);
	out -> total = js -> count;
	for (size_t i = 0; i < js -> count; i++)
	{
		switch (js -> jobs [i] -> status)
		{
			case JOB_QUEUED: out -> queued++;
				break;
			case JOB_RUNNING: out -> running++;
				break;
			default: out -> finished++;
				break;
		}
	}
	out -> solver_threads = js -> cfg.solver_threads;
	out -> search_threads = js -> cfg.search_threads;
	out -> search_processes = js -> cfg.search_processes;
	out -> max_time_ms = js -> cfg.max_time_ms;
	pthread_mutex_unlock (&js -> lock);
}
