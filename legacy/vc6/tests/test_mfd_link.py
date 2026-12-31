#!/usr/bin/env python3
"""End-to-end serial link timeout test for mfd_node using a simulated BC."""

import os
import queue
import re
import socket
import struct
import subprocess
import sys
import threading
import time

STARTUP_TIMEOUT = 5.0
EVENT_TIMEOUT = 3.0
SOCKET_TIMEOUT = 2.0
SPAM_INTERVAL = 0.08


def crc16_ccitt_false(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def float_words(value):
    bits = struct.unpack("<I", struct.pack("<f", value))[0]
    return (bits >> 16) & 0xFFFF, bits & 0xFFFF


def nav_payload(nav_sequence, timestamp_ms):
    payload = bytearray(
        struct.pack(
            "<IQ",
            nav_sequence & 0xFFFFFFFF,
            timestamp_ms & 0xFFFFFFFFFFFFFFFF,
        )
    )
    for value in (2.5, 0.5, 0.8, 150.0, 10000.0):
        payload += struct.pack("<HH", *float_words(value))
    for value in (1.0, 2.0, 90.0, 160.0, 39.9, 116.4):
        payload += struct.pack("<HH", *float_words(value))
    payload += struct.pack("<HH", 7, 0)
    payload += struct.pack("<HH", *float_words(12.5))
    payload += struct.pack("<HH", *float_words(135.0))
    if len(payload) != 68:
        raise AssertionError("unexpected navigation payload size")
    return bytes(payload)


def make_frame(frame_sequence, nav_sequence, timestamp_ms, bad_crc=False):
    payload = nav_payload(nav_sequence, timestamp_ms)
    frame = bytearray()
    frame += b"\xA5\x5A"
    frame += bytes((1, 1))
    frame += struct.pack("<HH", frame_sequence & 0xFFFF, len(payload))
    frame += payload
    crc = crc16_ccitt_false(frame[2:])
    frame += struct.pack("<H", crc)
    if bad_crc:
        frame[-1] ^= 0xFF
    return bytes(frame)


def find_free_port():
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]
    finally:
        sock.close()


def connect_retry(port, timeout):
    deadline = time.monotonic() + timeout
    last_error = None
    while time.monotonic() < deadline:
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.settimeout(0.5)
        try:
            sock.connect(("127.0.0.1", port))
            sock.settimeout(SOCKET_TIMEOUT)
            return sock
        except OSError as exc:
            last_error = exc
            sock.close()
            time.sleep(0.05)
    raise AssertionError("could not connect to MFD on port %d: %s" % (port, last_error))


class MfdProcess(object):
    def __init__(self, binary, port):
        self.lines = []
        self.events = []
        self.seqs = []
        self.eof = False
        self.queue = queue.Queue()
        self.proc = subprocess.Popen(
            [
                binary,
                "--serial-mode",
                "tcp",
                "--serial-bind",
                "127.0.0.1",
                "--serial-port",
                str(port),
            ],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            universal_newlines=True,
            bufsize=1,
        )
        self.thread = threading.Thread(target=self._reader)
        self.thread.daemon = True
        self.thread.start()

    def _reader(self):
        try:
            for line in self.proc.stdout:
                self.queue.put(line.rstrip("\r\n"))
        finally:
            self.queue.put(None)

    def _handle_line(self, line):
        self.lines.append(line)
        text = line.strip()
        if text == "[MFD] LINK LOST":
            self.events.append("LOST")
        elif text == "[MFD] LINK RESTORED":
            self.events.append("RESTORED")
        match = re.match(r"^\[MFD\] seq=(\d+)\b", text)
        if match:
            self.seqs.append(int(match.group(1)))

    def _consume(self, timeout):
        try:
            item = self.queue.get(timeout=timeout)
        except queue.Empty:
            return
        if item is None:
            self.eof = True
        else:
            self._handle_line(item)

    def _diagnostic(self, message):
        tail = " | ".join(self.lines[-8:])
        return "%s; events=%r seqs=%r last_lines=%s" % (
            message,
            self.events,
            self.seqs,
            tail,
        )

    def wait(self, predicate, timeout, description, tick=None, tick_interval=SPAM_INTERVAL):
        deadline = time.monotonic() + timeout
        next_tick = time.monotonic() if tick is not None else None
        while not predicate(self):
            now = time.monotonic()
            if now >= deadline:
                raise AssertionError(self._diagnostic("timeout waiting for " + description))
            if self.eof:
                rc = self.proc.poll()
                raise AssertionError(
                    self._diagnostic(
                        "MFD output ended while waiting for %s (rc=%r)" % (description, rc)
                    )
                )
            if tick is not None and now >= next_tick:
                tick()
                next_tick = time.monotonic() + tick_interval
            self._consume(min(0.05, max(0.0, deadline - now)))

    def pump_for(self, duration, tick=None, tick_interval=SPAM_INTERVAL):
        deadline = time.monotonic() + duration
        next_tick = time.monotonic() if tick is not None else None
        while not self.eof:
            now = time.monotonic()
            if now >= deadline:
                break
            if tick is not None and now >= next_tick:
                tick()
                next_tick = time.monotonic() + tick_interval
            self._consume(min(0.05, max(0.0, deadline - now)))

    def close(self):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=2.0)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=2.0)
        self.thread.join(timeout=1.0)
        if self.proc.stdout is not None:
            self.proc.stdout.close()


def send_frame(sock, frame):
    try:
        sock.sendall(frame)
    except OSError as exc:
        raise AssertionError("failed sending frame to MFD: %s" % exc)


def run_test(binary):
    port = find_free_port()
    mfd = None
    sock = None
    try:
        mfd = MfdProcess(binary, port)
        sock = connect_retry(port, STARTUP_TIMEOUT)

        frame1 = make_frame(1, 1, 101)
        send_frame(sock, frame1)
        mfd.wait(lambda m: len(m.seqs) >= 1, EVENT_TIMEOUT, "valid frame seq=1")
        if mfd.seqs != [1]:
            raise AssertionError(mfd._diagnostic("unexpected initial seq output"))
        if mfd.events:
            raise AssertionError(mfd._diagnostic("unexpected initial link events"))

        frame2 = make_frame(2, 2, 202)
        sock.sendall(frame2[: len(frame2) // 2])
        sock.close()
        sock = None

        mfd.wait(
            lambda m: len(m.events) >= 1,
            EVENT_TIMEOUT,
            "LINK LOST after half-frame disconnect",
        )
        if mfd.events != ["LOST"]:
            raise AssertionError(mfd._diagnostic("expected only LINK LOST"))
        if mfd.seqs != [1]:
            raise AssertionError(mfd._diagnostic("partial frame produced output"))

        sock = connect_retry(port, STARTUP_TIMEOUT)
        frame3 = make_frame(3, 3, 303)
        send_frame(sock, frame3)
        mfd.wait(
            lambda m: len(m.events) >= 2 and len(m.seqs) >= 2,
            EVENT_TIMEOUT,
            "LINK RESTORED and seq=3 after reconnect",
        )
        if mfd.events != ["LOST", "RESTORED"]:
            raise AssertionError(mfd._diagnostic("unexpected reconnect events"))
        if mfd.seqs != [1, 3]:
            raise AssertionError(mfd._diagnostic("unexpected reconnect seq output"))

        bad_crc = make_frame(4, 4, 404, bad_crc=True)

        def spam_duplicate_and_bad_crc():
            send_frame(sock, frame3)
            send_frame(sock, bad_crc)

        mfd.wait(
            lambda m: len(m.events) >= 3,
            EVENT_TIMEOUT,
            "LINK LOST despite duplicate frame and bad CRC",
            tick=spam_duplicate_and_bad_crc,
        )
        if mfd.events != ["LOST", "RESTORED", "LOST"]:
            raise AssertionError(mfd._diagnostic("duplicate or bad CRC renewed link"))
        if mfd.seqs != [1, 3]:
            raise AssertionError(mfd._diagnostic("duplicate or bad CRC produced output"))

        mfd.pump_for(0.3, tick=spam_duplicate_and_bad_crc)
        if mfd.events != ["LOST", "RESTORED", "LOST"]:
            raise AssertionError(mfd._diagnostic("link changed while down"))
        if mfd.seqs != [1, 3]:
            raise AssertionError(mfd._diagnostic("bad CRC produced output while down"))

        frame5 = make_frame(5, 5, 505)
        send_frame(sock, frame5)
        mfd.wait(
            lambda m: len(m.events) >= 4 and len(m.seqs) >= 3,
            EVENT_TIMEOUT,
            "LINK RESTORED and seq=5 after recovery",
        )
        if mfd.events != ["LOST", "RESTORED", "LOST", "RESTORED"]:
            raise AssertionError(mfd._diagnostic("unexpected recovery events"))
        if mfd.seqs != [1, 3, 5]:
            raise AssertionError(mfd._diagnostic("unexpected recovery seq output"))
        if mfd.proc.poll() is not None:
            raise AssertionError(mfd._diagnostic("MFD exited before test completed"))
    finally:
        if sock is not None:
            try:
                sock.close()
            except OSError:
                pass
        if mfd is not None:
            mfd.close()


def main():
    if len(sys.argv) != 2:
        sys.stderr.write("usage: test_mfd_link.py /path/to/mfd_node\n")
        return 2
    binary = sys.argv[1]
    if not os.path.isfile(binary):
        sys.stderr.write("mfd_node binary not found: %s\n" % binary)
        return 2
    try:
        run_test(binary)
    except AssertionError as exc:
        sys.stderr.write("FAIL: %s\n" % exc)
        return 1
    print("PASS: MFD link loss/restore and timeout behavior verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())
