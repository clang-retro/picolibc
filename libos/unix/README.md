# The UNIX layer

This directory has the UNIX calls that the IRIX, Solaris and BSD
layers of picolibc share: processes, signals, directories, terminals, `mmap`,
System V IPC, user-mode threads and the other UNIX 98 interfaces.
With it, the IRIX, Solaris, FreeBSD, NetBSD and OpenBSD sysroots supply 709 of the 710 UNIX 98
interfaces.

Refer to [doc/unix-layer.md](../../doc/unix-layer.md) for the design,
the files and the limits.
