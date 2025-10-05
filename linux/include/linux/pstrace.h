// include/linux/pstrace.h
#ifndef _LINUX_PSTRACE_H
#define _LINUX_PSTRACE_H

#include <linux/types.h>

long sys_pstrace_enable(pid_t pid);
long sys_pstrace_disable(void);

#endif /* _LINUX_PSTRACE_H */