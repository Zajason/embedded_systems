/*
 * test_greeting.c - Lab 4, Exercise 2, question 3.
 * Calls the new system call sys_greeting (ARM EABI number 386) with the team number.
 * The kernel writes "Greeting from kernel and team no N (...)" to its log: see dmesg.
 *
 * Build (host):  arm-linux-gnueabihf-gcc -Wall -O0 test_greeting.c -o test_greeting
 * Run (guest):   ./test_greeting [team_no]; dmesg | tail -1
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>

#ifndef __NR_greeting
#define __NR_greeting 386 /* the libc headers come from the toolchain, which has no such call */
#endif

#define TEAM_NO 12 /* our team; another number can be given as argument */

int main(int argc, char *argv[])
{
	int team_no = argc > 1 ? atoi(argv[1]) : TEAM_NO;
	long ret = syscall(__NR_greeting, team_no);

	if (ret < 0) {
		/* on the old kernel: ENOSYS, "Function not implemented" */
		fprintf(stderr, "syscall %d failed: %s\n", __NR_greeting, strerror(errno));
		return 1;
	}
	printf("syscall %d (greeting) returned %ld, team no %d: see dmesg\n",
	       __NR_greeting, ret, team_no);
	return 0;
}
