// seeed_studio/shared/host_tests/check.h
// Purpose:
//   What the host tests share: checks, and a process of its own for each test.
// Copyright (c) 2026 David Mercer
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Commercial use or distribution requires a separate written agreement: https://github.com/dewmercer/SenseCAPWeather
#pragma once

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

// Failed checks so far.
static int s_failures = 0;
// Counts and prints a failure unless the condition is true.
#define OK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); s_failures++; } } while (0)
// Runs a test as if the device had just started: in a process of its own, as the
// firmware's modules keep state. test: a function without arguments.
#define FRESH(test) fresh(#test, test)

// FRESH()'s work. name: for the output. test: it. Returns: nothing (void); adds to s_failures.
static inline void fresh(const char *name, void (*test)(void))
{
    int status = 0;
    fflush(stdout);
    const pid_t child = fork();
    if (child == 0) {
        s_failures = 0;
        test();
        fflush(stdout);
        _exit(s_failures != 0);
    }
    if (child < 0 || waitpid(child, &status, 0) != child || status != 0) {
        printf("FAIL %s\n", name);
        s_failures++;
    }
}

// Prints the result. name: of the tests. Returns: main()'s exit status, 0 if all passed, else 1.
static inline int finish(const char *name)
{
    if (s_failures == 0) printf("%s: all passed\n", name);
    else printf("%s: %d FAILED\n", name, s_failures);
    return s_failures != 0;
}
