/*
 * kernel/greeting.c - Lab 4, Exercise 2 (Embedded Systems Design, NTUA ECE)
 *
 * New system call sys_greeting(team_no): writes
 *   "Greeting from kernel and team no <team_no> (<team name>)"
 * to the kernel log with printk. ARM EABI number 386 (__NR_greeting).
 */
#include <linux/kernel.h>
#include <linux/syscalls.h>

#define TEAM_NAME "Metsis - Zakynthinos"

SYSCALL_DEFINE1(greeting, int, team_no)
{
	printk(KERN_INFO "Greeting from kernel and team no %d (%s)\n",
	       team_no, TEAM_NAME);
	return 0;
}
