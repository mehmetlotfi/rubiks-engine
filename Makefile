#!/bin/sh
#
#  rubiks-engine - A standalone Rubik’s Cube solving engine that provides a simple API for external applications to solve 3×3×3 cubes.
#
#  Copyright (C) 2026  Mehmet Lotfi
#
#  This program is free software: you can redistribute it and/or modify
#  it under the terms of the GNU General Public License as published by
#  the Free Software Foundation, either version 3 of the License, or
#  (at your option) any later version.
#
#  This program is distributed in the hope that it will be useful,
#  but WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#  GNU General Public License for more details.
#
#  You should have received a copy of the GNU General Public License
#  along with this program.  If not, see <https://www.gnu.org/licenses/>.
#

CC      = cc
CFLAGS  = -std=c11 -O2 -Wall -Wextra -pthread -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Iinclude 
LDFLAGS = -pthread
LIBS    = 
PREFIX  = /usr/local
TARGET  = rubiks-engine

LIB_OBJS = build/cli.o build/endpoint.o build/manpage.o build/pager.o build/strbuf.o build/http.o build/http_server.o build/json.o build/params.o build/api.o build/api_common.o build/api_info.o build/api_cube.o build/api_solve.o build/jobs.o build/tablestore.o build/pdb.o build/optimal.o build/twophase.o build/symmetry.o build/solve.o build/tables.o build/coord.o build/cubie.o build/facelet.o build/moves.o build/search_ctl.o build/threadpool.o build/signal_handler.o build/lbl.o
OBJS     = build/main.o $(LIB_OBJS)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS) $(LIBS)

build/main.o: src/main.c include/api.h include/common.h include/http.h \
 include/strbuf.h include/jobs.h include/cubie.h include/solve.h \
 include/search_ctl.h include/tablestore.h include/pdb.h \
 include/defaults.h include/cli.h include/cubie.h include/http.h \
 include/http_server.h include/endpoint.h include/defaults.h \
 include/threadpool.h include/jobs.h include/pager.h \
 include/signal_handler.h include/tables.h include/coord.h \
 include/tablestore.h include/version.h include/threadpool.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/main.c -o build/main.o

build/cli.o: src/cli.c include/cli.h include/common.h include/defaults.h \
 include/version.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/cli.c -o build/cli.o

build/endpoint.o: src/endpoint.c include/endpoint.h include/common.h \
 include/defaults.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/endpoint.c -o build/endpoint.o

build/manpage.o: src/manpage.c include/manpage.h include/common.h \
 include/strbuf.h include/defaults.h include/version.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/manpage.c -o build/manpage.o

build/pager.o: src/pager.c include/pager.h include/common.h \
 include/manpage.h include/strbuf.h include/strbuf.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/pager.c -o build/pager.o

build/strbuf.o: src/strbuf.c include/strbuf.h include/common.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/strbuf.c -o build/strbuf.o

build/http.o: src/http.c include/http.h include/common.h include/strbuf.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/http.c -o build/http.o

build/http_server.o: src/http_server.c include/http_server.h \
 include/common.h include/endpoint.h include/defaults.h include/http.h \
 include/strbuf.h include/threadpool.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/http_server.c -o build/http_server.o

build/json.o: src/json.c include/json.h include/common.h include/strbuf.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/json.c -o build/json.o

build/params.o: src/params.c include/params.h include/common.h \
 include/http.h include/strbuf.h include/json.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/params.c -o build/params.o

build/api.o: src/api.c include/api_internal.h include/api.h \
 include/common.h include/http.h include/strbuf.h include/jobs.h \
 include/cubie.h include/solve.h include/search_ctl.h \
 include/tablestore.h include/pdb.h include/json.h include/params.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/api.c -o build/api.o

build/api_common.o: src/api_common.c include/api_internal.h include/api.h \
 include/common.h include/http.h include/strbuf.h include/jobs.h \
 include/cubie.h include/solve.h include/search_ctl.h \
 include/tablestore.h include/pdb.h include/json.h include/params.h \
 include/facelet.h include/moves.h include/solve.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/api_common.c -o build/api_common.o

build/api_info.o: src/api_info.c include/api_internal.h include/api.h \
 include/common.h include/http.h include/strbuf.h include/jobs.h \
 include/cubie.h include/solve.h include/search_ctl.h \
 include/tablestore.h include/pdb.h include/json.h include/params.h \
 include/version.h include/facelet.h include/moves.h include/solve.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/api_info.c -o build/api_info.o

build/api_cube.o: src/api_cube.c include/api_internal.h include/api.h \
 include/common.h include/http.h include/strbuf.h include/jobs.h \
 include/cubie.h include/solve.h include/search_ctl.h \
 include/tablestore.h include/pdb.h include/json.h include/params.h \
 include/facelet.h include/moves.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/api_cube.c -o build/api_cube.o

build/api_solve.o: src/api_solve.c include/api_internal.h include/api.h \
 include/common.h include/http.h include/strbuf.h include/jobs.h \
 include/cubie.h include/solve.h include/search_ctl.h \
 include/tablestore.h include/pdb.h include/json.h include/params.h \
 include/defaults.h include/facelet.h include/moves.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/api_solve.c -o build/api_solve.o

build/jobs.o: src/jobs.c include/jobs.h include/common.h include/cubie.h \
 include/solve.h include/search_ctl.h include/tablestore.h include/pdb.h \
 include/facelet.h include/threadpool.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/jobs.c -o build/jobs.o

build/tablestore.o: src/tablestore.c include/tablestore.h \
 include/common.h include/pdb.h include/cubie.h include/version.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/tablestore.c -o build/tablestore.o

build/pdb.o: src/pdb.c include/pdb.h include/common.h include/cubie.h \
 include/version.h include/coord.h include/tables.h include/coord.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/pdb.c -o build/pdb.o

build/optimal.o: src/optimal.c include/optimal.h include/common.h \
 include/cubie.h include/pdb.h include/search_ctl.h include/coord.h \
 include/tables.h include/coord.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/optimal.c -o build/optimal.o

build/twophase.o: src/twophase.c include/twophase.h include/common.h \
 include/cubie.h include/search_ctl.h include/tables.h include/coord.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/twophase.c -o build/twophase.o

build/symmetry.o: src/symmetry.c include/symmetry.h include/common.h \
 include/cubie.h include/facelet.h include/moves.h include/strbuf.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/symmetry.c -o build/symmetry.o

build/solve.o: src/solve.c include/solve.h include/common.h \
 include/cubie.h include/search_ctl.h include/tablestore.h include/pdb.h \
 include/defaults.h include/lbl.h include/moves.h include/strbuf.h \
 include/optimal.h include/symmetry.h include/tables.h include/coord.h \
 include/twophase.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/solve.c -o build/solve.o

build/tables.o: src/tables.c include/tables.h include/common.h \
 include/coord.h include/cubie.h include/cubie.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/tables.c -o build/tables.o

build/coord.o: src/coord.c include/coord.h include/common.h \
 include/cubie.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/coord.c -o build/coord.o

build/cubie.o: src/cubie.c include/cubie.h include/common.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/cubie.c -o build/cubie.o

build/facelet.o: src/facelet.c include/facelet.h include/common.h \
 include/cubie.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/facelet.c -o build/facelet.o

build/moves.o: src/moves.c include/moves.h include/common.h \
 include/strbuf.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/moves.c -o build/moves.o

build/search_ctl.o: src/search_ctl.c include/search_ctl.h \
 include/common.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/search_ctl.c -o build/search_ctl.o

build/threadpool.o: src/threadpool.c include/threadpool.h \
 include/common.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/threadpool.c -o build/threadpool.o

build/signal_handler.o: src/signal_handler.c include/signal_handler.h \
 include/common.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/signal_handler.c -o build/signal_handler.o

build/lbl.o: src/lbl.c include/lbl.h include/common.h include/cubie.h \
 include/facelet.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c src/lbl.c -o build/lbl.o

clean:
	rm -rf build $(TARGET)

distclean: clean
	rm -f Makefile

install: $(TARGET)
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp $(TARGET) $(DESTDIR)$(PREFIX)/bin/$(TARGET)
	chmod 755 $(DESTDIR)$(PREFIX)/bin/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/$(TARGET)

.PHONY: all clean distclean install uninstall
