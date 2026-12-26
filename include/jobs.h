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

#ifndef RUBIKS_JOBS_H
#define RUBIKS_JOBS_H

#include "common.h"
#include "cubie.h"
#include "solve.h"
#include "tablestore.h"

#define JOB_ID_LEN 12

typedef enum
{
	JOB_QUEUED = 0 , JOB_RUNNING , JOB_DONE , JOB_FAILED , JOB_CANCELLED
} JobStatus;

const char * job_status_name (JobStatus s);

typedef struct
{
	char id [JOB_ID_LEN + 1];
	JobStatus status;
	int level;
	double time_limit_ms;
	char start_cube [N_FACELETS + 1];
	bool has_result;
	SolveResult result;
	char error [160];
	size_t position;
	int stage;
	int best_len;
	int lower_bound;
	unsigned long long nodes;
	double age_ms;
	double run_ms;
} JobInfo;

typedef struct JobStore JobStore;

typedef struct
{
	int solver_threads;
	int search_threads;
	int search_processes;
	size_t max_jobs;
	size_t queue_capacity;
	double max_time_ms;
	double keep_finished_ms;
} JobStoreConfig;

JobStore * jobstore_create (const JobStoreConfig * cfg , TableStore * tables);

void jobstore_begin_shutdown (JobStore * js);

void jobstore_destroy (JobStore * js);

Result jobstore_submit (JobStore * js , const Cubie * cube , int level ,
double time_limit_ms , char id_out [JOB_ID_LEN + 1]);

bool jobstore_get (JobStore * js , const char * id , JobInfo * out);

bool jobstore_wait (JobStore * js , const char * id , double timeout_ms , JobInfo * out);

Result jobstore_advance (JobStore * js , const char * id , size_t count ,
JobInfo * snap , size_t * from , size_t * to , bool * found);

Result jobstore_seek (JobStore * js , const char * id , size_t position ,
JobInfo * snap , bool * found);

bool jobstore_cancel (JobStore * js , const char * id);

bool jobstore_remove (JobStore * js , const char * id);

size_t jobstore_list (JobStore * js , JobInfo * out , size_t cap);

typedef struct
{
	size_t total , queued , running , finished;
	int solver_threads , search_threads , search_processes;
	double max_time_ms;
} JobStats;
void jobstore_stats (JobStore * js , JobStats * out);

#endif
