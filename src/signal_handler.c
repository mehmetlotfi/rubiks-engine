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

#include "signal_handler.h"
#include "string.h"
#include "unistd.h"

#define WAKE_SIGNAL SIGUSR2

static void write_stderr (const char * msg)
{
	ssize_t r = write (STDERR_FILENO , msg , strlen (msg));
	(void) r;
}

static void * watcher_main (void * arg)
{
	SignalState * st = (SignalState *) arg;
	for (;;)
	{
		int sig = 0;
		if (sigwait (&st -> wait_set , &sig) != 0) continue;
		if (sig == WAKE_SIGNAL) break;
		pthread_mutex_lock (&st -> lock);
		int seen = ++st -> signals_seen;
		CleanupFn fn = st -> cleanup_fn;
		void * fn_arg = st -> cleanup_arg;
		if (seen == 1)
		{
			atomic_store (&st -> shutdown_requested , true);
			pthread_cond_broadcast (&st -> cv);
			if (fn != NULL) st -> cleanup_running = true;
		}
		pthread_mutex_unlock (&st -> lock);
		if (seen == 1)
		{
			write_stderr ("\nShutting down safely... (press Ctrl+C again to force)\n");
			if (fn != NULL)
			{
				fn (fn_arg);
				pthread_mutex_lock (&st -> lock);
				st -> cleanup_running = false;
				pthread_cond_broadcast (&st -> cv);
				pthread_mutex_unlock (&st -> lock);
			}
		}
		else
		{
			write_stderr ("Forced exit.\n");
			_exit (130);
		}
	}
	return NULL;
}

Result signal_init (SignalState * st)
{
	if (st == NULL) return RS_ERR_ARG;
	memset (st , 0 , sizeof (*st));
	atomic_init (&st -> shutdown_requested , false);
	signal (SIGPIPE , SIG_IGN);
	sigemptyset (&st -> wait_set);
	sigaddset (&st -> wait_set , SIGINT);
	sigaddset (&st -> wait_set , SIGTERM);
	sigaddset (&st -> wait_set , SIGHUP);
	sigaddset (&st -> wait_set , WAKE_SIGNAL);
	if (pthread_sigmask (SIG_BLOCK , &st -> wait_set , NULL) != 0) return RS_ERR_THREAD;
	if (pthread_mutex_init (&st -> lock , NULL) != 0) return RS_ERR_THREAD;
	if (pthread_cond_init (&st -> cv , NULL) != 0)
	{
		pthread_mutex_destroy (&st -> lock);
		return RS_ERR_THREAD;
	}
	if (pthread_create (&st -> watcher , NULL , watcher_main , st) != 0)
	{
		pthread_cond_destroy (&st -> cv);
		pthread_mutex_destroy (&st -> lock);
		return RS_ERR_THREAD;
	}
	st -> running = true;
	return RS_OK;
}

Result signal_install_cleanup (SignalState * st , CleanupFn fn , void * arg)
{
	if (st == NULL || fn == NULL) return RS_ERR_ARG;
	pthread_mutex_lock (&st -> lock);
	if (st -> cleanup_fn != NULL)
	{
		pthread_mutex_unlock (&st -> lock);
		return RS_ERR_STATE;
	}
	st -> cleanup_fn = fn;
	st -> cleanup_arg = arg;
	pthread_mutex_unlock (&st -> lock);
	return RS_OK;
}

void signal_remove_cleanup (SignalState * st)
{
	if (st == NULL) return;
	pthread_mutex_lock (&st -> lock);
	st -> cleanup_fn = NULL;
	st -> cleanup_arg = NULL;
	while (st -> cleanup_running)
		pthread_cond_wait (&st -> cv , &st -> lock);
	pthread_mutex_unlock (&st -> lock);
}

bool signal_shutdown_requested (const SignalState * st)
{
	return st != NULL && atomic_load (&((SignalState *) st) -> shutdown_requested);
}

void signal_wait_for_shutdown (SignalState * st)
{
	if (st == NULL) return;
	pthread_mutex_lock (&st -> lock);
	while (!atomic_load (&st -> shutdown_requested))
		pthread_cond_wait (&st -> cv , &st -> lock);
	pthread_mutex_unlock (&st -> lock);
}

Result signal_shutdown (SignalState * st)
{
	if (st == NULL) return RS_ERR_ARG;
	if (!st -> running) return RS_OK;
	pthread_kill (st -> watcher , WAKE_SIGNAL);
	pthread_join (st -> watcher , NULL);
	st -> running = false;
	pthread_cond_destroy (&st -> cv);
	pthread_mutex_destroy (&st -> lock);
	return RS_OK;
}
