# mycp — Design and Implementation Breakdown

## Overview

The `mycp` program is a simplified implementation of a file copy utility similar to the UNIX `cp` command. It was developed incrementally across five milestones, each introducing system-level programming concepts from file I/O, file metadata, and buffered I/O.

The program supports optional flags that modify behavior, including permission preservation, no-clobber semantics, symbolic links, sparse file handling, and buffered copying.

---

## General Design Approach

The implementation follows a modular structure:

* Argument parsing is handled separately using `getopt`
* Each major feature is implemented in its own function:

  * `copy_raw()` → low-level system call copy
  * `copy_stdio()` → buffered stdio copy
  * `copy_symlink()` → symbolic link creation
* Centralized error handling is done via helper functions:

  * `die()` → prints error and exits
  * `cleanup_and_die()` → removes partial output and exits

This separation improves readability, maintainability, and correctness.

---

## Milestone 1 — Basic File Copy (Raw I/O)

The first step was implementing a basic file copy using low-level system calls.

### Key Steps:

1. Open source file in read-only mode using `open`
2. Create or truncate destination file using `open` with:

   * `O_WRONLY | O_CREAT | O_TRUNC`
3. Copy data using a loop:

   * Read chunks into a buffer using `read`
   * Write data using `write`
4. Handle partial writes:

   * Since `write` may not write all bytes, a loop ensures all data is written
5. Track total bytes copied
6. Close both file descriptors

### Error Handling:

* Every system call is checked
* On failure:

  * Print error using `strerror(errno)`
  * Remove destination file using `unlink`
  * Exit with non-zero status

---

## Milestone 2 — No-Clobber and Permission Preservation

### No-Clobber (`-n`)

This prevents overwriting an existing destination file.

Implementation:

* Use `O_EXCL` with `O_CREAT` in `open`
* If the file exists, `open` fails with `EEXIST`

Important Design Note:

* Avoid using `access()` before `open()` because it introduces a race condition (TOCTOU issue)

---

### Preserve Permissions (`-p`)

Goal: Ensure destination file has same permissions as source.

Steps:

1. Use `stat()` on source file to obtain metadata
2. After copying:

   * Apply permissions using `chmod`
3. If running as root:

   * Preserve ownership using `chown`

Reason:

* File creation is affected by `umask`, which may remove permission bits
* Explicit `chmod` ensures correct permissions

---

## Milestone 3 — Symbolic Link Support (`-s`)

Instead of copying file contents, a symbolic link is created.

### Steps:

1. Use `lstat()` to verify source exists
2. Check that destination does not exist
3. Create symbolic link using `symlink`
4. Verify link creation using `lstat`

Behavior:

* Does not copy file data
* Always behaves like no-clobber

---

## Milestone 4 — Sparse File Handling (`-S`)

Sparse files contain "holes" (unallocated zero regions).

### Detection:

* Compare:

  * Logical size (`st_size`)
  * Allocated blocks (`st_blocks * 512`)
* If allocated size is smaller → file is sparse

### Implementation Strategy:

1. During read loop:

   * Check if buffer contains only zero bytes
2. If buffer is all zeros:

   * Skip writing and move file offset using `lseek`
3. If buffer contains data:

   * Write normally

### Final Step:

* Use `ftruncate` to ensure correct file size

### Benefit:

* Prevents writing unnecessary zero bytes
* Saves disk space

---

## Milestone 5 — Buffered I/O and Verbose Mode

### Buffered Copy (`-b`)

Switch from system calls to standard I/O functions.

Steps:

1. Open files using `fopen`
2. Copy data using:

   * `fread`
   * `fwrite`
3. Allocate buffer using `malloc`
4. Apply full buffering using `setvbuf`
5. Use `ferror` to detect errors

Additional Feature:

* Use `fileno` to obtain file descriptor
* Use `fstat` to retrieve metadata

---

### Verbose Mode (`-v`)

After successful execution, print:

```
mycp: 'source' -> 'dest' (N bytes copied)
```

Implementation:

* Use `fprintf(stderr, ...)`
* Set `stderr` to line-buffered using `setvbuf` to ensure immediate output

---

## Error Handling Strategy

The program enforces strict error handling:

* All system calls and library functions are checked
* On failure:

  * Partial destination file is removed
  * Error message is printed
  * Program exits immediately

This ensures no corrupted or incomplete files remain.

---

## Design Tradeoffs

* Raw I/O provides fine-grained control but requires careful handling of partial writes
* Buffered I/O simplifies implementation and improves performance
* Sparse file support adds complexity but improves storage efficiency

---

## Benchmark Observation

Buffered I/O (`-b`) is faster than raw system calls because:

* It reduces the number of system calls
* Uses user-space buffering to batch operations

---

## Possible Improvements

* Support recursive directory copy
* Add progress reporting for large files
* Handle more file types (e.g., FIFOs, devices)
* Improve sparse detection with more granular scanning

---

## Conclusion

This project demonstrates practical use of:

* Low-level file I/O (Chapter 3)
* File metadata and links (Chapter 4)
* Buffered I/O (Chapter 5)

It highlights the tradeoffs between performance, correctness, and system-level control.
