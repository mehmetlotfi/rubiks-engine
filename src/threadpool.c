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

#include "threadpool.h"
#include "stdlib.h"
#include "string.h"
#include "errno.h"

static void * worker_main (void * arg)
{
	ThreadPool * p = (ThreadPool *) arg;
	for (;;)
	{
		pthread_mutex_lock (&p -> lock);
		while (p -> queue_len == 0 && p -> state == POOL_RUNNING)
		{
			pthread_cond_wait (&p -> cv_work , &p -> lock);
		}
		if (p -> state != POOL_RUNNING && p -> queue_len == 0)
		{
			pthread_mutex_unlock (&p -> lock);
			break;
		}
		Task t = p -> queue [p -> queue_head];
		p -> queue_head = (p -> queue_head + 1) % p -> queue_cap;
		p -> queue_len--;
		pthread_mutex_unlock (&p -> lock);
		if (t.func != NULL)
		{
			t.func (t.arg);
		}
		pthread_mutex_lock (&p -> lock);
		p -> outstanding--;
		if (p -> outstanding == 0)
		{
			pthread_cond_broadcast (&p -> cv_done);
		}
		pthread_mutex_unlock (&p -> lock);
	}
	return NULL;
}

Result threadpool_create (ThreadPool * p , size_t worker_count , size_t queue_cap)
{
	if (p == NULL || worker_count == 0 || queue_cap < 4)
	{
		return RS_ERR_ARG;
	}
	memset (p , 0 , sizeof (*p));
	p -> workers = calloc (worker_count , sizeof (pthread_t));
	p -> queue = calloc (queue_cap , sizeof (Task));
	if (p -> workers == NULL || p -> queue == NULL)
	{
		free (p -> workers);
		free (p -> queue);
		return RS_ERR_MEMORY;
	}
	p -> worker_count = worker_count;
	p -> queue_cap = queue_cap;
	p -> queue_head = 0;
	p -> queue_tail = 0;
	p -> queue_len = 0;
	p -> outstanding = 0;
	p -> state = POOL_RUNNING;
	if (pthread_mutex_init (&p -> lock , NULL) != 0)
	{
		free (p -> workers);
		free (p -> queue);
		return RS_ERR_THREAD;
	}
	if (pthread_cond_init (&p -> cv_work , NULL) != 0)
	{
		pthread_mutex_destroy (&p -> lock);
		free (p -> workers);
		free (p -> queue);
		return RS_ERR_THREAD;
	}
	if (pthread_cond_init (&p -> cv_done , NULL) != 0)
	{
		pthread_cond_destroy (&p -> cv_work);
		pthread_mutex_destroy (&p -> lock);
		free (p -> workers);
		free (p -> queue);
		return RS_ERR_THREAD;
	}
	for (size_t i = 0; i < worker_count; i++)
	{
		if (pthread_create (&p -> workers [i] , NULL , worker_main , p) != 0)
		{
			p -> state = POOL_DRAINING;
			pthread_cond_broadcast (&p -> cv_work);
			for (size_t j = 0; j < i; j++) pthread_join (p -> workers [j] , NULL);
			pthread_cond_destroy (&p -> cv_work);
			pthread_cond_destroy (&p -> cv_done);
			pthread_mutex_destroy (&p -> lock);
			free (p -> workers);
			free (p -> queue);
			return RS_ERR_THREAD;
		}
	}
	return RS_OK;
}

Result threadpool_submit (ThreadPool * p , TaskFunc func , void * arg)
{
	if (p == NULL || func == NULL) return RS_ERR_ARG;
	pthread_mutex_lock (&p -> lock);
	if (p -> state != POOL_RUNNING)
	{
		pthread_mutex_unlock (&p -> lock);
		return RS_ERR_STATE;
	}
	if (p -> queue_len >= p -> queue_cap)
	{
		pthread_mutex_unlock (&p -> lock);
		return RS_ERR_INTERNAL;
	}
	p -> queue [p -> queue_tail].func = func;
	p -> queue [p -> queue_tail].arg = arg;
	p -> queue_tail = (p -> queue_tail + 1) % p -> queue_cap;
	p -> queue_len++;
	p -> outstanding++;
	pthread_cond_signal (&p -> cv_work);
	pthread_mutex_unlock (&p -> lock);
	return RS_OK;
}

Result threadpool_wait (ThreadPool * p)
{
	if (p == NULL) return RS_ERR_ARG;
	pthread_mutex_lock (&p -> lock);
	while (p -> outstanding > 0)
	{
		pthread_cond_wait (&p -> cv_done , &p -> lock);
	}
	pthread_mutex_unlock (&p -> lock);
	return RS_OK;
}

Result threadpool_destroy (ThreadPool * p)
{
	if (p == NULL) return RS_ERR_ARG;
	if (p -> state == POOL_JOINED) return RS_OK;
	pthread_mutex_lock (&p -> lock);
	p -> state = POOL_DRAINING;
	pthread_cond_broadcast (&p -> cv_work);
	pthread_mutex_unlock (&p -> lock);
	for (size_t i = 0; i < p -> worker_count; i++)
	{
		pthread_join (p -> workers [i] , NULL);
	}
	pthread_cond_destroy (&p -> cv_work);
	pthread_cond_destroy (&p -> cv_done);
	pthread_mutex_destroy (&p -> lock);
	free (p -> workers);
	free (p -> queue);
	p -> workers = NULL;
	p -> queue = NULL;
	p -> state = POOL_JOINED;
	return RS_OK;
}
