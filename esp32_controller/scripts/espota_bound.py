"""Run PlatformIO's espota.py with its UDP invitation bound to --host_ip."""

import runpy
import socket
import sys


def host_ip_from_arguments(arguments):
    for index, argument in enumerate(arguments):
        if argument.startswith("--host_ip="):
            return argument.split("=", 1)[1]
        if argument in ("-I", "--host_ip") and index + 1 < len(arguments):
            return arguments[index + 1]
    return ""


if len(sys.argv) < 2:
    raise SystemExit("PlatformIO espota.py path is required")

original_uploader = sys.argv.pop(1)
source_ip = host_ip_from_arguments(sys.argv[1:])
if not source_ip or source_ip == "0.0.0.0":
    raise SystemExit("A concrete --host_ip is required on this dual-interface Mac")

OriginalSocket = socket.socket


class SourceBoundSocket(OriginalSocket):
    def sendto(self, data, address, *args):
        if self.type & socket.SOCK_DGRAM and self.getsockname()[1] == 0:
            self.bind((source_ip, 0))
        return super().sendto(data, address, *args)


socket.socket = SourceBoundSocket
runpy.run_path(original_uploader, run_name="__main__")

