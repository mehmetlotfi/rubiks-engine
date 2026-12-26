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

#include "api.h"
#include "defaults.h"
#include "cli.h"
#include "cubie.h"
#include "http.h"
#include "http_server.h"
#include "jobs.h"
#include "pager.h"
#include "signal_handler.h"
#include "tables.h"
#include "tablestore.h"
#include "version.h"
#include "threadpool.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "unistd.h"

typedef struct
{
	HttpServer * server;
	JobStore * jobs;
} ShutdownTargets;

static void on_shutdown (void * arg)
{
	ShutdownTargets * t = arg;
	jobstore_begin_shutdown (t -> jobs);
	http_server_stop (t -> server);
}

static int build_tables_only (const CliOptions * o)
{
	TableStore * ts = tablestore_create (o -> cache_dir [0] ? o -> cache_dir : NULL);
	if (ts == NULL)
	{
		fprintf (stderr , "error: out of memory\n");
		return 2;
	}
	printf ("Building the pattern databases (about a minute the first time)...\n");
	fflush (stdout);
	const PatternDb * db = tablestore_wait (ts , 0 , NULL);
	TableInfo ti;
	tablestore_info (ts , &ti);
	int rc = 0;
	if (db == NULL)
	{
		fprintf (stderr , "error: the databases could not be built\n");
		rc = 2;
	}
	else printf ("Ready (%s). Directory: %s\n" , ti.from_cache ? "loaded from cache" : "built and saved" , ti.dir);
	tablestore_destroy (ts);
	return rc;
}

int main (int argc , char ** argv)
{
	const char * prog = PROGRAM_NAME;
	int exit_code = 0;
	CliOptions opt;
	if (cli_parse (argc , argv , &opt) != RS_OK)
	{
		cli_usage (prog);
		return 1;
	}
	if (opt.show_version)
	{
		printf ("%s %s\n" , PROGRAM_NAME , PROGRAM_VERSION);
		return 0;
	}
	if (opt.show_help)
	{
		return pager_show_manual (prog) == RS_OK ? 0 : 1;
	}
	if (tables_init () != RS_OK)
	{
		fprintf (stderr , "error: cannot build the solver tables\n");
		return 2;
	}
	if (opt.build_tables)
	{
		exit_code = build_tables_only (&opt);
		return exit_code;
	}
	http_set_logging (!opt.quiet);
	SignalState signals;
	if (signal_init (&signals) != RS_OK)
	{
		fprintf (stderr , "error: cannot set up signal handling\n");
		return 2;
	}
	TableStore * tables = tablestore_create (opt.cache_dir [0] ? opt.cache_dir : NULL);
	JobStoreConfig jc = {
		.solver_threads = opt.solvers , .search_threads = opt.search_threads ,
		.search_processes = opt.search_processes ,
		.max_jobs = DEFAULT_MAX_JOBS , .queue_capacity = DEFAULT_JOB_QUEUE ,
		.max_time_ms = opt.max_time_s * 1000.0 , .keep_finished_ms = DEFAULT_KEEP_FINISHED_MS
	};
	JobStore * jobs = tables ? jobstore_create (&jc , tables) : NULL;
	ThreadPool http_pool;
	bool pool_ok = false;
	HttpServer * server = NULL;
	char err [256] = "";
	if (jobs == NULL)
	{
		fprintf (stderr , "error: cannot create the job store\n");
		exit_code = 2;
		goto cleanup;
	}
	if (threadpool_create (&http_pool , (size_t) opt.http_threads , DEFAULT_HTTP_QUEUE) != RS_OK)
	{
		fprintf (stderr , "error: cannot create the HTTP thread pool\n");
		exit_code = 2;
		goto cleanup;
	}
	pool_ok = true;
	Endpoint ep;
	{
		const char * operands [2] = { opt.bind , opt.port };
		Result rc = opt.bind [0] ? endpoint_parse (2 , operands , &ep , err , sizeof err)
		: endpoint_parse (1 , &operands [1] , &ep , err , sizeof err);
		if (rc != RS_OK)
		{
			fprintf (stderr , "error: %s\n" , err);
			exit_code = 1;
			goto cleanup;
		}
	}
	ApiContext api = { jobs , tables , opt.default_level , now_ms () , atoi (opt.port) };
	server = http_server_create (&ep , &http_pool , api_handle , &api , err , sizeof err);
	if (server == NULL)
	{
		fprintf (stderr , "error: %s\n" , err);
		exit_code = 2;
		goto cleanup;
	}
	ShutdownTargets targets = { server , jobs };
	signal_install_cleanup (&signals , on_shutdown , &targets);
	if (!opt.no_tables && !opt.lazy_tables) tablestore_start (tables);
	printf ("%s %s listening (API %s). Give one of these addresses to a client:\n" , PROGRAM_NAME , PROGRAM_VERSION , PROGRAM_API_VERSION);
	http_server_print_urls (server , stdout);
	printf ("Default level %d, %d HTTP threads, %d solvers. Pattern databases: %s.\n" ,
	opt.default_level , opt.http_threads , opt.solvers ,
	opt.no_tables ? "disabled" : (opt.lazy_tables ? "on first level-4 request" : "loading in the background"));
	printf ("Press Ctrl+C to stop.\n");
	fflush (stdout);
	if (!signal_shutdown_requested (&signals)) http_server_run (server);
	cleanup:
	signal_remove_cleanup (&signals);
	if (jobs != NULL) jobstore_begin_shutdown (jobs);
	if (pool_ok) threadpool_destroy (&http_pool);
	if (server != NULL) http_server_destroy (server);
	if (jobs != NULL) jobstore_destroy (jobs);
	if (tables != NULL) tablestore_destroy (tables);
	signal_shutdown (&signals);
	if (exit_code == 0) printf ("Server stopped.\n");
	return exit_code;
}
