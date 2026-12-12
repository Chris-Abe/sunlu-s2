#!/usr/bin/env python3
"""Idle-only network stall acceptance. Never starts heat or changes settings."""
import argparse
import json
import socket
import time
from verify_live import Device, read_sse


def idle(d):
    s = d.request('/api/status')
    assert s['mode'] == 'standby' and s['online'] and not s['fan'] and s['heater_duty'] == 0
    assert not s['sn8_fault'] and not s['schedule_epoch']
    return s


def response(sock):
    sock.settimeout(3)
    data = b''
    while b'\r\n\r\n' not in data:
        chunk = sock.recv(8192)
        assert chunk, 'Connection closed before response headers'
        data += chunk
    return data


def check_progress(before, after, seconds):
    frames = after['spi_transactions'] - before['spi_transactions']
    assert frames >= seconds * 35, (frames, seconds)
    assert after['control_timing']['gaps_over_250ms'] == before['control_timing']['gaps_over_250ms']
    assert after['control_timing']['gaps_over_1500ms'] == before['control_timing']['gaps_over_1500ms']
    assert not after['executor_outputs']['fan'] and after['executor_outputs']['heater_duty'] == 0
    return frames


def main(host):
    d = Device(host)
    first = idle(d)
    config = d.request('/api/config')
    token = config['api_token']
    request = f'GET /events?token={token} HTTP/1.1\r\nHost: {host}:81\r\n\r\n'.encode()
    # A valid request split across normal Wi-Fi-sized delays still connects.
    for delay in (0.03, 0.07):
        with socket.create_connection((host, 81), timeout=3) as c:
            c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            c.sendall(request[:8]); time.sleep(delay); c.sendall(request[8:])
            assert b'200 OK' in response(c)
    print('PASS fragmented SSE requests at 30/70 ms', flush=True)
    before = idle(d)
    with socket.create_connection((host, 81), timeout=3) as c:
        c.sendall(b'GET /events?'); start = time.monotonic(); c.settimeout(1)
        assert c.recv(1024) == b'', 'Expired candidate was not closed'
        elapsed = time.monotonic() - start
        assert 0.07 <= elapsed <= 0.5, elapsed
    after = idle(d)
    assert after['network_recovery']['sse_read_timeouts'] > before['network_recovery']['sse_read_timeouts']
    print('PASS stalled SSE candidate closed after %.3f s' % elapsed, flush=True)
    # An unauthenticated candidate must not evict an already established stream.
    with socket.create_connection((host, 81), timeout=3) as healthy:
        healthy.sendall(request); healthy_data = response(healthy); assert b'200 OK' in healthy_data
        with socket.create_connection((host, 81), timeout=3) as rejected:
            rejected.sendall(b'GET /events?token=invalid HTTP/1.1\r\n\r\n')
            assert b'401 Unauthorized' in response(rejected)
        healthy.settimeout(3)
        while healthy_data.count(b'data:') < 2:
            chunk = healthy.recv(16384); assert chunk, 'Healthy SSE was disconnected'
            healthy_data += chunk
    print('PASS invalid candidate preserves healthy SSE', flush=True)
    # Partial HTTP headers stall WebServer parsing, while SPI must continue.
    before = idle(d); start = time.monotonic()
    with socket.create_connection((host, 80), timeout=3) as c:
        c.sendall(b'GET /api/status HTTP/1.1\r\nHost: dryer\r\nX-Slow: ')
        for _ in range(20):
            c.sendall(b'x'); time.sleep(.15)
        c.sendall(b'\r\n\r\n'); assert b'200 OK' in response(c)
    duration = time.monotonic() - start; after = idle(d)
    frames = check_progress(before, after, duration)
    print('PASS slow HTTP headers: %d SPI frames in %.2f s' % (frames, duration), flush=True)
    # Tiny receive window + unread full trace exercises synchronous response sending.
    before = idle(d)
    history = d.request('/api/history')
    saved = next((x['id'] for x in history['sessions'] if x['has_samples']), None)
    path = f'/api/history/session?id={saved}' if saved else '/api/history'
    with socket.socket() as c:
        c.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 512)
        c.settimeout(3); c.connect((host, 80))
        c.sendall(f'GET {path} HTTP/1.1\r\nHost: dryer\r\n\r\n'.encode())
        time.sleep(5)
    after = idle(d); frames = check_progress(before, after, 5)
    print('PASS slow HTTP reader: %d SPI frames during 5 s unread response' % frames, flush=True)
    # At least three sequential stream events after stress, no stream on/off cycle.
    with socket.create_connection((host, 81), timeout=3) as c:
        c.sendall(request); data = response(c); c.settimeout(5)
        deadline = time.monotonic() + 5
        while data.count(b'data:') < 3 and time.monotonic() < deadline:
            chunk = c.recv(16384); assert chunk; data += chunk
        assert data.count(b'data:') >= 3
    final = idle(d)
    assert final['esp_uptime_s'] >= first['esp_uptime_s'], 'S3 rebooted'
    assert d.request('/api/config') == config, 'Configuration changed'
    assert final['network_recovery']['sse_timeout_ms'] == 100
    print(json.dumps({'result':'PASS','control_timing':final['control_timing'],
                      'network_recovery':final['network_recovery'],
                      'errors':{k:final[k]-first[k] for k in ('spi_response_crc_errors','spi_sequence_errors','sn8_frame_aborts')}}),flush=True)

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host', default='sunlu-s2-s3.local')
    main(parser.parse_args().host)
