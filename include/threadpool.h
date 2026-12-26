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

#ifndef RUBIKS_THREADPOOL_H
#define RUBIKS_THREADPOOL_H

#include "common.h"
#include "pthread.h"

typedef void * (*TaskFunc)(void * arg);

typedef struct
{
	TaskFunc func;
	void * arg;
} Task;

typedef enum
{
	POOL_RUNNING = 0 ,
	POOL_DRAINING = 1 ,
	POOL_JOINED = 2
} PoolState;

typedef struct
{
	pthread_t * workers;
	size_t worker_count;
	Task * queue;
	size_t queue_cap;
	size_t queue_head;
	size_t queue_tail;
	size_t queue_len;
	size_t outstanding;
	pthread_mutex_t lock;
	pthread_cond_t cv_work;
	pthread_cond_t cv_done;
	PoolState state;
} ThreadPool;

Result threadpool_create (ThreadPool * p ,
size_t worker_count ,
size_t queue_cap);

Result threadpool_submit (ThreadPool * p , TaskFunc func , void * arg);

Result threadpool_wait (ThreadPool * p);

Result threadpool_destroy (ThreadPool * p);

#endif
