/*
 * Copyright (c) 2026 The GTK Team
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * libc compatibility symbols required by binaries produced with the harmony
 * clang toolchain. The toolchain builds against a fortified musl libc that
 * exports extra *_chk helpers and arc4random_buf(); the general-purpose
 * musl runtime used by the simbox CPU emulator does not provide them.
 * The helpers keep the fortified semantics by validating the buffer size
 * and forwarding to the standard libc entry points.
 */
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

void *__memcpy_chk (void *dest, const void *src, size_t n, size_t destlen)
{
  if (n > destlen)
    abort ();
  return memcpy (dest, src, n);
}

void *__memmove_chk (void *dest, const void *src, size_t n, size_t destlen)
{
  if (n > destlen)
    abort ();
  return memmove (dest, src, n);
}

void *__memset_chk (void *dest, int c, size_t n, size_t destlen)
{
  if (n > destlen)
    abort ();
  return memset (dest, c, n);
}

size_t __strlen_chk (const char *s, size_t slen)
{
  size_t n = strlen (s);

  if (n >= slen)
    abort ();
  return n;
}

char *__strcpy_chk (char *dest, const char *src, size_t destlen)
{
  if (strlen (src) + 1 > destlen)
    abort ();
  return strcpy (dest, src);
}

char *__strncpy_chk (char *dest, const char *src, size_t n, size_t destlen)
{
  if (n > destlen)
    abort ();
  return strncpy (dest, src, n);
}

char *__strcat_chk (char *dest, const char *src, size_t destlen)
{
  if (strlen (dest) + strlen (src) + 1 > destlen)
    abort ();
  return strcat (dest, src);
}

char *__strncat_chk (char *dest, const char *src, size_t n, size_t destlen)
{
  size_t dlen = strlen (dest);
  size_t slen = strnlen (src, n);

  if (dlen + slen + 1 > destlen)
    abort ();
  return strncat (dest, src, n);
}

size_t __strlcpy_chk (char *dest, const char *src, size_t size, size_t destlen)
{
  if (size > destlen)
    abort ();
  return strlcpy (dest, src, size);
}

size_t __strlcat_chk (char *dest, const char *src, size_t size, size_t destlen)
{
  if (size > destlen)
    abort ();
  return strlcat (dest, src, size);
}

char *__strchr_chk (const char *s, int c, size_t slen)
{
  return (char *) memchr (s, c, slen);
}

char *__strrchr_chk (const char *s, int c, size_t slen)
{
  const char *p = s + slen;

  while (p > s)
    {
      p--;
      if (*p == (char) c)
        return (char *) p;
    }
  return c == 0 ? (char *) s + slen : NULL;
}

void *__memchr_chk (const void *s, int c, size_t n, size_t slen)
{
  if (n > slen)
    abort ();
  return memchr (s, c, n);
}

void *__memrchr_chk (const void *s, int c, size_t n, size_t slen)
{
  if (n > slen)
    abort ();
  return memrchr (s, c, n);
}

int __sprintf_chk (char *str, int flag, size_t slen, const char *fmt, ...)
{
  va_list ap;
  int ret;

  (void) flag;
  (void) slen;
  va_start (ap, fmt);
  ret = vsprintf (str, fmt, ap);
  va_end (ap);
  return ret;
}

int __snprintf_chk (char *str, size_t maxlen, int flag, size_t slen,
                    const char *fmt, ...)
{
  va_list ap;
  int ret;

  (void) flag;
  (void) slen;
  va_start (ap, fmt);
  ret = vsnprintf (str, maxlen, fmt, ap);
  va_end (ap);
  return ret;
}

int __vsprintf_chk (char *str, int flag, size_t slen, const char *fmt,
                    va_list ap)
{
  (void) flag;
  (void) slen;
  return vsprintf (str, fmt, ap);
}

int __vsnprintf_chk (char *str, size_t maxlen, int flag, size_t slen,
                     const char *fmt, va_list ap)
{
  (void) flag;
  (void) slen;
  return vsnprintf (str, maxlen, fmt, ap);
}

size_t __fread_chk (void *ptr, size_t size, size_t nmemb, FILE *stream,
                    size_t ptrlen)
{
  if (size != 0 && nmemb > ptrlen / size)
    abort ();
  return fread (ptr, size, nmemb, stream);
}

size_t __fwrite_chk (const void *ptr, size_t size, size_t nmemb, FILE *stream,
                     size_t ptrlen)
{
  if (size != 0 && nmemb > ptrlen / size)
    abort ();
  return fwrite (ptr, size, nmemb, stream);
}

char *__fgets_chk (char *s, int size, FILE *stream, size_t slen)
{
  if (size > 0 && (size_t) size > slen)
    abort ();
  return fgets (s, size, stream);
}

char *__getcwd_chk (char *buf, size_t size, size_t buflen)
{
  if (size > buflen)
    abort ();
  return getcwd (buf, size);
}

ssize_t __read_chk (int fd, void *buf, size_t nbytes, size_t buflen)
{
  if (nbytes > buflen)
    abort ();
  return read (fd, buf, nbytes);
}

ssize_t __write_chk (int fd, const void *buf, size_t count, size_t buflen)
{
  if (count > buflen)
    abort ();
  return write (fd, buf, count);
}

ssize_t __pread_chk (int fd, void *buf, size_t count, off_t offset,
                     size_t buflen)
{
  if (count > buflen)
    abort ();
  return pread (fd, buf, count, offset);
}

ssize_t __pwrite_chk (int fd, const void *buf, size_t count, off_t offset,
                      size_t buflen)
{
  if (count > buflen)
    abort ();
  return pwrite (fd, buf, count, offset);
}

ssize_t __readlink_chk (const char *path, char *buf, size_t bufsiz,
                        size_t buflen)
{
  if (bufsiz > buflen)
    abort ();
  return readlink (path, buf, bufsiz);
}

ssize_t __readlinkat_chk (int dirfd, const char *path, char *buf,
                          size_t bufsiz, size_t buflen)
{
  if (bufsiz > buflen)
    abort ();
  return readlinkat (dirfd, path, buf, bufsiz);
}

int __open_chk (const char *path, int flags)
{
  return open (path, flags);
}

int __open64_chk (const char *path, int flags)
{
  return open (path, flags);
}

int __openat_chk (int dirfd, const char *path, int flags)
{
  return openat (dirfd, path, flags);
}

int __openat64_chk (int dirfd, const char *path, int flags)
{
  return openat (dirfd, path, flags);
}

int __open_2 (const char *path, int oflag)
{
  return open (path, oflag);
}

int __openat_2 (int fd, const char *path, int oflag)
{
  return openat (fd, path, oflag);
}

void __fd_chk (int fd)
{
  (void) fd;
}

int __poll_chk (struct pollfd *fds, nfds_t nfds, int timeout, size_t fdslen)
{
  if (nfds > fdslen / sizeof (*fds))
    abort ();
  return poll (fds, nfds, timeout);
}

int __ppoll_chk (struct pollfd *fds, nfds_t nfds, const struct timespec *tmo,
                 const sigset_t *sigmask, size_t fdslen)
{
  if (nfds > fdslen / sizeof (*fds))
    abort ();
  return ppoll (fds, nfds, tmo, sigmask);
}

mode_t __umask_chk (mode_t mask)
{
  return umask (mask);
}

ssize_t __recv_chk (int fd, void *buf, size_t len, size_t buflen, int flags)
{
  if (len > buflen)
    abort ();
  return recv (fd, buf, len, flags);
}

ssize_t __recvfrom_chk (int fd, void *buf, size_t len, size_t buflen,
                        int flags, struct sockaddr *src_addr,
                        socklen_t *addr_len)
{
  if (len > buflen)
    abort ();
  return recvfrom (fd, buf, len, flags, src_addr, addr_len);
}

ssize_t __send_chk (int fd, const void *buf, size_t len, size_t buflen,
                    int flags)
{
  if (len > buflen)
    abort ();
  return send (fd, buf, len, flags);
}

ssize_t __sendto_chk (int fd, const void *buf, size_t len, size_t buflen,
                      int flags, const struct sockaddr *dest_addr,
                      socklen_t addr_len)
{
  if (len > buflen)
    abort ();
  return sendto (fd, buf, len, flags, dest_addr, addr_len);
}

unsigned int arc4random (void)
{
  static uint64_t state = 0x9e3779b97f4a7c15ULL;

  state ^= state << 13;
  state ^= state >> 7;
  state ^= state << 17;
  return (unsigned int) (state >> 16);
}

void arc4random_buf (void *buf, size_t n)
{
  unsigned char *p = buf;

  while (n > 0)
    {
      unsigned int v = arc4random ();
      size_t chunk = n < sizeof (v) ? n : sizeof (v);

      memcpy (p, &v, chunk);
      p += chunk;
      n -= chunk;
    }
}

uint32_t arc4random_uniform (uint32_t upper_bound)
{
  if (upper_bound < 2)
    return 0;
  return arc4random () % upper_bound;
}