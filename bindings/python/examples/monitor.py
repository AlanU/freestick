# Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
"""Shows controllers as they connect and what they send. Ctrl+C ends it.

    python examples/monitor.py          # named inputs
    python examples/monitor.py --raw    # also raw element values
"""

import sys

from freestick import (ControllerConnected, ControllerDisconnected, EventsLost, FreeStick, InputChanged,
                       MappingSource, RawInput)

UNVERIFIED = (MappingSource.COMMUNITY, MappingSource.AUTOMATIC)


def describe(freestick, device_id):
    info = freestick.controller(device_id)
    if info is None:
        return
    unverified = " (unverified mapping)" if info.mapping_source in UNVERIFIED else ""
    print(f"[{info.id}] {info.name or 'Controller'}: {info.button_count} buttons, {info.axis_count} axes, "
          f"{len(info.inputs)} named inputs, through {info.api.name}{unverified}")


def main():
    with FreeStick(raw_input="--raw" in sys.argv[1:]) as freestick:
        print("Connect a controller and press its buttons. Ctrl+C ends.")
        while True:
            freestick.wait()
            for event in freestick.read_events():
                match event:
                    case ControllerConnected():
                        describe(freestick, event.device_id)
                    case ControllerDisconnected():
                        print(f"[{event.device_id}] disconnected")
                    case InputChanged(mapped=True):
                        print(f"[{event.device_id}] {event.input.name} {event.action.name} {event.value:.3f}")
                    case InputChanged():
                        print(f"[{event.device_id}] element {event.element_id:#x} {event.value:.3f} (no mapping)")
                    case RawInput():
                        print(f"[{event.device_id}] raw {event.element_id:#x} = {event.value} "
                              f"({event.minimum}..{event.maximum})")
                    case EventsLost():
                        print(f"{event.count} events lost")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
