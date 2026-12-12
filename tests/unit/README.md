# Unit tests on native_sim

The firmware's own source files, compiled unchanged for Zephyr's `native_sim`
board and run as a program on the build machine. No board, no flash.

```sh
west twister -T Portenta_Machine_Control_Explorer/tests/unit -p native_sim/native/64
```

Run it from the west workspace, on Linux: `native_sim` does not build on
Windows. CI runs it on every push (`.github/workflows/build.yml`).

## What is covered

| Unit | File | What the tests hold it to |
| --- | --- | --- |
| The write token | `app/src/auth.c` | exact match only: prefix, one extra character, one byte changed at either end, and case all refused; 16..64 characters of `A-Z a-z 0-9 - _` only, because `/io` does not percent-decode; a refused set changes nothing; survives a settings reload; a cleared token does not come back. Runs on the real settings and non-volatile storage (NVS) stack. |
| The `/io` form parser | `app/src/form_field.c` | a key matches only a whole field name at a field's start (`v` is not `val`, `token` is not `xtoken`); the first duplicate wins; a value too long for its buffer is refused, never truncated. |
| The CANopen object dictionary | `app/src/co_sdo.c` | every object and sub-index reads back with the right size bits; absent objects, absent sub-indexes, read-only writes, short and segmented writes each get their own abort code; a heartbeat write applies and reads back; a stopped node and a request too short to carry an index get no reply at all. |
| The hostname rule | `app/src/hostname_rule.c` | 1..63 of `a-z`, `0-9` and `-`, no hyphen at either end, and exactly `len` bytes read. |

`form_field.c` and `co_sdo.c` were split out of `io_post.cpp` and
`canopen.c` so they could be tested; the logic moved unchanged and the
firmware calls them as before. What stayed behind - the HTTP plumbing, the CAN
transmit, the counters - needs the board.

## Proved to fail

Every suite passed on its first run, which by itself shows only that it
compiles. So each unit was broken on purpose, one change at a time, and the
suite run against it. All nine were refused, each by the test written for it:

| Change to the unit | Caught by |
| --- | --- |
| `form_field`: key matched without its `=` | `test_absent`, `test_key_matches_only_whole_and_at_field_start` |
| `form_field`: long value truncated to fit | `test_never_truncates` |
| `auth`: length dropped from the compare | `test_exact_token_only` |
| `auth`: 16-character minimum removed | `test_length_bounds` |
| `auth`: character rule removed | `test_only_form_safe_characters` |
| `co_sdo`: size bits count used bytes | `test_every_object_reads_with_its_width` |
| `co_sdo`: read-only write answered "no object" | `test_writes_that_must_be_refused` |
| `co_sdo`: answers while stopped | `test_silence` |
| `hostname_rule`: hyphen allowed at either end | `test_refuses` |

Repeat that whenever a test is loosened.
