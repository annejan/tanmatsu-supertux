// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Read before each file of the engine. Its files come from the pack, and
// what it writes takes the old file's place only when it is whole.

#pragma once

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "sx_app.h"
#include "sx_files.h"

#define fopen       sx_fopen
#define fclose      sx_fclose
#define exit(value) sx_stop(value)
