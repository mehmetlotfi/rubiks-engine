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

#include "pager.h"
#include "manpage.h"
#include "strbuf.h"
#include "signal.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "unistd.h"

static bool command_exists (const char * name)
{
	const char * path = getenv ("PATH");
	if (path == NULL) return false;
	char * copy = strdup (path);
	if (copy == NULL) return false;
	bool found = false;
	for (char * dir = strtok (copy , ":"); dir != NULL && !found; dir = strtok (NULL , ":"))
	{
		char full [1024];
		snprintf (full , sizeof (full) , "%s/%s" , dir , name);
		found = (access (full , X_OK) == 0);
	}
	free (copy);
	return found;
}

static bool pipe_to (const char * cmd , const char * text , size_t len)
{
	void (*old)(int) = signal (SIGPIPE , SIG_IGN);
	FILE * p = popen (cmd , "w");
	if (p == NULL)
	{
		signal (SIGPIPE , old);
		return false;
	}
	fwrite (text , 1 , len , p);
	pclose (p);
	signal (SIGPIPE , old);
	return true;
}

Result pager_show_manual (const char * prog)
{
	bool tty = isatty (STDOUT_FILENO);
	const char * env = getenv ("PAGER");
	bool use_less = false;
	const char * cmd = NULL;
	if (tty)
	{
		if (env != NULL && env [0] != '\0')
		{
			cmd = env;
		}
		else if (command_exists ("less"))
		{
			cmd = "less -R";
			use_less = true;
		}
		else if (command_exists ("more"))
		{
			cmd = "more";
		}
	}
	StrBuf text;
	strbuf_init (&text);
	manpage_render (&text , prog , use_less);
	if (!strbuf_ok (&text))
	{
		strbuf_free (&text);
		return RS_ERR_MEMORY;
	}
	if (cmd == NULL || !pipe_to (cmd , text.data , text.len))
	{
		if (use_less)
		{
			strbuf_free (&text);
			strbuf_init (&text);
			manpage_render (&text , prog , false);
		}
		fwrite (text.data , 1 , text.len , stdout);
		fflush (stdout);
	}
	strbuf_free (&text);
	return RS_OK;
}
