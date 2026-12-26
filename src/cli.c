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

#include "cli.h"
#include "defaults.h"
#include "version.h"
#include "errno.h"
#include "getopt.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "unistd.h"

static const struct option LONG_OPTIONS [] = {
	{ "port" , required_argument , NULL , 'p' } ,
	{ "bind" , required_argument , NULL , 'b' } ,
	{ "default-level" , required_argument , NULL , 'l' } ,
	{ "threads" , required_argument , NULL , 't' } ,
	{ "solvers" , required_argument , NULL , 's' } ,
	{ "search-threads" , required_argument , NULL , 'S' } ,
	{ "processes" , required_argument , NULL , 'P' } ,
	{ "max-time" , required_argument , NULL , 'm' } ,
	{ "cache-dir" , required_argument , NULL , 'c' } ,
	{ "no-tables" , no_argument , NULL , 'n' } ,
	{ "lazy-tables" , no_argument , NULL , 'z' } ,
	{ "build-tables" , no_argument , NULL , 'B' } ,
	{ "quiet" , no_argument , NULL , 'q' } ,
	{ "version" , no_argument , NULL , 'V' } ,
	{ "help" , no_argument , NULL , 'h' } ,
	{ NULL , 0 , NULL , 0 }
};

void cli_usage (const char * prog)
{
	fprintf (stderr ,
	"Usage: %s [-p PORT] [-b ADDRESS] [-l LEVEL] [-t N] [-s N] [-S N] [-P N] [-m SECONDS]\n"
	"          [-c DIR] [-n] [-z] [-B] [-q]\n"
	"       %s -V | --version\n"
	"       %s -h | --help      (full manual)\n" , prog , prog , prog);
}

static bool parse_long (const char * s , long min , long max , long * out)
{
	char * end = NULL;
	errno = 0;
	long v = strtol (s , &end , 10);
	if (end == s || *end != '\0' || errno != 0 || v < min || v > max) return false;
	*out = v;
	return true;
}

Result cli_parse (int argc , char ** argv , CliOptions * o)
{
	long cpus = sysconf (_SC_NPROCESSORS_ONLN);
	if (cpus < 1) cpus = 1;
	memset (o , 0 , sizeof (*o));
	snprintf (o -> port , sizeof o -> port , "%s" , DEFAULT_PORT);
	snprintf (o -> bind , sizeof o -> bind , "%s" , DEFAULT_BIND_ADDRESS);
	o -> default_level = DEFAULT_LEVEL;
	o -> http_threads = DEFAULT_HTTP_THREADS;
	o -> solvers = DEFAULT_SOLVERS > 0 ? DEFAULT_SOLVERS : (int) cpus;
	o -> search_threads = DEFAULT_SEARCH_THREADS > 0 ? DEFAULT_SEARCH_THREADS : (int) cpus;
	o -> search_processes = DEFAULT_SEARCH_PROCESSES;
	o -> max_time_s = DEFAULT_MAX_TIME_S;
	o -> lazy_tables = !DEFAULT_TABLES_AT_START;
	const char * prog = PROGRAM_NAME;
	optind = 1;
	int c;
	long v;
	while ((c = getopt_long (argc , argv , "p:b:l:t:s:S:P:m:c:nzBqVh" , LONG_OPTIONS , NULL)) != -1)
	{
		switch (c)
		{
			case 'p':
				if (!parse_long (optarg , 1 , 65535 , &v))
				{
					fprintf (stderr , "%s: port must be 1-65535\n" , prog);
					return RS_ERR_ARG;
				}
				snprintf (o -> port , sizeof o -> port , "%ld" , v);
				break;
			case 'b':
				if (strlen (optarg) >= sizeof o -> bind)
				{
					fprintf (stderr , "%s: address too long\n" , prog);
					return RS_ERR_ARG;
				}
				snprintf (o -> bind , sizeof o -> bind , "%s" , optarg);
				break;
			case 'l':
				if (!parse_long (optarg , 1 , 4 , &v))
				{
					fprintf (stderr , "%s: level must be 1-4\n" , prog);
					return RS_ERR_ARG;
				}
				o -> default_level = (int) v;
				break;
			case 't':
				if (!parse_long (optarg , 1 , 256 , &v))
				{
					fprintf (stderr , "%s: --threads must be 1-256\n" , prog);
					return RS_ERR_ARG;
				}
				o -> http_threads = (int) v;
				break;
			case 's':
				if (!parse_long (optarg , 1 , 256 , &v))
				{
					fprintf (stderr , "%s: --solvers must be 1-256\n" , prog);
					return RS_ERR_ARG;
				}
				o -> solvers = (int) v;
				break;
			case 'S':
				if (!parse_long (optarg , 1 , 256 , &v))
				{
					fprintf (stderr , "%s: --search-threads must be 1-256\n" , prog);
					return RS_ERR_ARG;
				}
				o -> search_threads = (int) v;
				break;
			case 'P':
				if (!parse_long (optarg , 0 , 64 , &v))
				{
					fprintf (stderr , "%s: --processes must be 0-64 (0 = automatic, 1 = threads only)\n" , prog);
					return RS_ERR_ARG;
				}
				o -> search_processes = (int) v;
				break;
			case 'm':
				if (!parse_long (optarg , 1 , 86400 , &v))
				{
					fprintf (stderr , "%s: --max-time must be 1-86400 seconds\n" , prog);
					return RS_ERR_ARG;
				}
				o -> max_time_s = (double) v;
				break;
			case 'c':
				if (strlen (optarg) >= sizeof o -> cache_dir)
				{
					fprintf (stderr , "%s: path too long\n" , prog);
					return RS_ERR_ARG;
				}
				snprintf (o -> cache_dir , sizeof o -> cache_dir , "%s" , optarg);
				break;
			case 'n': o -> no_tables = true;
				break;
			case 'z': o -> lazy_tables = true;
				break;
			case 'B': o -> build_tables = true;
				break;
			case 'q': o -> quiet = true;
				break;
			case 'V': o -> show_version = true;
				break;
			case 'h': o -> show_help = true;
				break;
			default: return RS_ERR_ARG;
		}
	}
	if (optind < argc)
	{
		fprintf (stderr , "%s: unexpected argument '%s'\n" , prog , argv [optind]);
		return RS_ERR_ARG;
	}
	if (o -> no_tables && o -> build_tables)
	{
		fprintf (stderr , "%s: --no-tables and --build-tables contradict each other\n" , prog);
		return RS_ERR_ARG;
	}
	return RS_OK;
}
