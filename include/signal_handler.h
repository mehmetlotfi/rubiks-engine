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

#ifndef RUBIKS_SIGNAL_HANDLER_H
#define RUBIKS_SIGNAL_HANDLER_H

#include "common.h"
#include "pthread.h"
#include "signal.h"
#include "stdatomic.h"

typedef void (*CleanupFn)(void * arg);

typedef struct
{
	pthread_t watcher;
	pthread_mutex_t lock;
	pthread_cond_t cv;
	CleanupFn cleanup_fn;
	void * cleanup_arg;
	sigset_t wait_set;
	int signals_seen;
	atomic_bool shutdown_requested;
	bool cleanup_running;
	bool running;
} SignalState;

Result signal_init (SignalState * st);

Result signal_install_cleanup (SignalState * st , CleanupFn fn , void * arg);

void signal_remove_cleanup (SignalState * st);

bool signal_shutdown_requested (const SignalState * st);

void signal_wait_for_shutdown (SignalState * st);

Result signal_shutdown (SignalState * st);

#endif
