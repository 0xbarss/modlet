#!/usr/bin/env python3
"""Cross-implementation checks between modlet and pymodbus 3.16.3.

Usage:
    uv venv .venv
    uv pip install -r interop/requirements.txt
    .venv/bin/python interop/run_interop.py build/modlet_interop
"""

import asyncio
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from pymodbus import ModbusDeviceIdentification
from pymodbus.client import AsyncModbusSerialClient, AsyncModbusTcpClient
from pymodbus.framer import FramerType
from pymodbus.pdu.file_message import FileRecord
from pymodbus.server import ModbusSerialServer, ModbusTcpServer
from pymodbus.simulator import DataType, SimData, SimDevice

BAUD = 115200
UNIT = 1
INITIAL_COILS = [1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1]
INITIAL_DISCRETE = [0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 1, 0, 1, 0]
INITIAL_HOLDING = [100, 200, 300, 400]
INITIAL_INPUT = [500, 600, 700, 800]
WRITTEN_COILS = [0, 1, 1, 0, 1, 0, 0, 1, 1, 0]
WRITTEN_REGISTERS = [9, 8, 7]
IDENTITY = {
    0: "modlet",
    1: "modlet-interop",
    2: "1.0.0",
    3: "https://example.com/modlet",
    4: "modlet interop server",
    5: "interop",
    6: "interop",
}


def make_identity():
    return ModbusDeviceIdentification(
        info={key: value.encode() for key, value in IDENTITY.items()}
    )


def make_device():
    return SimDevice(
        id=UNIT,
        simdata=(
            [SimData(0, values=[bool(v) for v in INITIAL_COILS], datatype=DataType.BITS)],
            [SimData(0, values=[bool(v) for v in INITIAL_DISCRETE], datatype=DataType.BITS)],
            [SimData(0, values=INITIAL_HOLDING, datatype=DataType.REGISTERS)],
            [SimData(0, values=INITIAL_INPUT, datatype=DataType.REGISTERS)],
        ),
    )


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


async def wait_port(port, timeout=5.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                return
        except OSError:
            await asyncio.sleep(0.05)
    raise RuntimeError(f"pymodbus tcp server did not listen on {port}")


def serial_pair(root):
    first = root / "modlet-a"
    second = root / "modlet-b"
    proc = subprocess.Popen(
        [
            "socat",
            "-d",
            "-d",
            f"pty,raw,echo=0,link={first}",
            f"pty,raw,echo=0,link={second}",
        ],
        stderr=subprocess.DEVNULL,
    )
    deadline = time.monotonic() + 5.0
    while time.monotonic() < deadline and not (first.exists() and second.exists()):
        time.sleep(0.05)
    if not (first.exists() and second.exists()):
        proc.terminate()
        proc.wait()
        raise RuntimeError("socat did not create the serial pair")
    return proc, str(first), str(second)


def stop_sync(proc):
    if proc is None or proc.poll() is not None:
        return
    proc.terminate()
    try:
        proc.wait(timeout=3)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()


async def stop_async(proc):
    if proc is None or proc.returncode is not None:
        return
    proc.terminate()
    try:
        await asyncio.wait_for(proc.wait(), 3)
    except asyncio.TimeoutError:
        proc.kill()
        await proc.wait()


async def run_process(cmd, timeout=60):
    proc = await asyncio.create_subprocess_exec(
        *cmd, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.PIPE
    )
    try:
        out, err = await asyncio.wait_for(proc.communicate(), timeout)
    except asyncio.TimeoutError:
        proc.kill()
        await proc.wait()
        raise RuntimeError(f"timeout: {' '.join(cmd)}") from None
    if proc.returncode != 0:
        raise RuntimeError(
            f"failed ({proc.returncode}): {' '.join(cmd)}\n"
            f"{out.decode(errors='replace')}{err.decode(errors='replace')}"
        )
    print(out.decode().strip())


def checked(response, what):
    if response.isError():
        raise AssertionError(f"{what}: {response}")
    return response


async def run_pymodbus_suite(client, label):
    response = checked(
        await client.read_coils(0, count=10, device_id=UNIT), "read coils"
    )
    assert [int(v) for v in response.bits[:10]] == INITIAL_COILS[:10]
    response = checked(
        await client.read_discrete_inputs(0, count=10, device_id=UNIT),
        "read discrete inputs",
    )
    assert [int(v) for v in response.bits[:10]] == INITIAL_DISCRETE[:10]
    response = checked(
        await client.read_holding_registers(0, count=4, device_id=UNIT),
        "read holding registers",
    )
    assert response.registers == INITIAL_HOLDING
    response = checked(
        await client.read_input_registers(0, count=4, device_id=UNIT),
        "read input registers",
    )
    assert response.registers == INITIAL_INPUT
    checked(await client.write_coil(2, False, device_id=UNIT), "write single coil")
    response = checked(
        await client.read_coils(2, count=1, device_id=UNIT), "read written coil"
    )
    assert response.bits[0] is False
    response = checked(
        await client.write_register(3, 0x1234, device_id=UNIT), "write single register"
    )
    assert response.registers == [0x1234]
    response = checked(
        await client.read_holding_registers(3, count=1, device_id=UNIT),
        "read written register",
    )
    assert response.registers == [0x1234]
    checked(
        await client.mask_write_register(
            address=3, and_mask=0xFF00, or_mask=0x0056, device_id=UNIT
        ),
        "mask write register",
    )
    response = checked(
        await client.read_holding_registers(3, count=1, device_id=UNIT),
        "read masked register",
    )
    assert response.registers == [0x1256]
    checked(
        await client.write_coils(
            0, [bool(v) for v in WRITTEN_COILS], device_id=UNIT
        ),
        "write multiple coils",
    )
    response = checked(
        await client.read_coils(0, count=10, device_id=UNIT), "read written coils"
    )
    assert [int(v) for v in response.bits[:10]] == WRITTEN_COILS
    checked(
        await client.write_registers(0, WRITTEN_REGISTERS, device_id=UNIT),
        "write multiple registers",
    )
    response = checked(
        await client.read_holding_registers(0, count=4, device_id=UNIT),
        "read written registers",
    )
    assert response.registers == [9, 8, 7, 0x1256]
    response = checked(
        await client.readwrite_registers(
            read_address=0,
            read_count=4,
            write_address=1,
            values=[0x1111, 0x2222],
            device_id=UNIT,
        ),
        "read/write multiple registers",
    )
    assert response.registers == [9, 0x1111, 0x2222, 0x1256]
    response = checked(
        await client.read_holding_registers(0, count=4, device_id=UNIT),
        "read after read/write multiple registers",
    )
    assert response.registers == [9, 0x1111, 0x2222, 0x1256]
    response = checked(
        await client.read_file_record(
            [FileRecord(file_number=0, record_number=0, record_length=4)],
            device_id=UNIT,
        ),
        "read file record",
    )
    assert struct.unpack(">2H", response.records[0].record_data) == (3000, 3001)
    written_file_record = struct.pack(">2H", 0x1111, 0x2222)
    response = checked(
        await client.write_file_record(
            [
                FileRecord(
                    file_number=0,
                    record_number=2,
                    record_data=written_file_record,
                )
            ],
            device_id=UNIT,
        ),
        "write file record",
    )
    assert response.records[0].record_data == written_file_record
    response = checked(
        await client.read_file_record(
            [FileRecord(file_number=0, record_number=2, record_length=4)],
            device_id=UNIT,
        ),
        "read written file record",
    )
    assert struct.unpack(">2H", response.records[0].record_data) == (0x1111, 0x2222)
    expected = {key: value.encode() for key, value in IDENTITY.items()}
    response = checked(
        await client.read_device_information(read_code=1, object_id=0, device_id=UNIT),
        "read device identification basic",
    )
    assert response.information == {key: expected[key] for key in (0, 1, 2)}
    response = checked(
        await client.read_device_information(read_code=2, object_id=0, device_id=UNIT),
        "read device identification regular",
    )
    assert response.information == expected
    response = checked(
        await client.read_device_information(read_code=3, object_id=0, device_id=UNIT),
        "read device identification extended",
    )
    assert response.information == expected
    response = checked(
        await client.read_device_information(read_code=4, object_id=4, device_id=UNIT),
        "read device identification specific",
    )
    assert response.information == {4: expected[4]}
    response = await client.read_device_information(
        read_code=4, object_id=0x07, device_id=UNIT
    )
    assert response.isError() and response.exception_code == 2
    response = await client.read_holding_registers(1000, count=1, device_id=UNIT)
    assert response.isError() and response.exception_code == 2
    assert response.function_code == 0x83
    print(f"ok: {label} all function codes and exception 02")


async def with_pymodbus_server(transport, endpoint, scenario):
    if transport == "tcp":
        server = ModbusTcpServer(
            make_device(), identity=make_identity(), address=("127.0.0.1", endpoint)
        )
    else:
        server = ModbusSerialServer(
            make_device(),
            identity=make_identity(),
            port=endpoint,
            baudrate=BAUD,
            timeout=1,
        )
    task = asyncio.create_task(server.serve_forever())
    try:
        if transport == "tcp":
            await wait_port(endpoint)
        else:
            await asyncio.sleep(0.5)
            if task.done():
                raise RuntimeError(f"pymodbus serial server failed: {task.exception()}")
        await scenario()
    finally:
        await server.shutdown()
        await task


async def modlet_client_against_pymodbus(harness, transport, endpoint, client_port=None):
    if client_port is None:
        client_port = endpoint
    if transport == "tcp":
        cmd = [harness, "client-tcp", "127.0.0.1", str(endpoint), str(UNIT)]
    else:
        cmd = [harness, "client-serial", client_port, str(BAUD), str(UNIT)]

    async def scenario():
        await run_process(cmd)

    await with_pymodbus_server(transport, endpoint, scenario)


def server_command(harness, transport, endpoint):
    if transport == "tcp":
        return [harness, "server-tcp", str(endpoint), str(UNIT)]
    return [harness, "server-serial", endpoint, str(BAUD), str(UNIT)]


async def pymodbus_client_against_modlet(harness, transport, endpoint, client_port):
    proc = await asyncio.create_subprocess_exec(
        *server_command(harness, transport, endpoint),
        stdout=asyncio.subprocess.PIPE,
        stderr=asyncio.subprocess.PIPE,
    )
    client = None
    try:
        line = await asyncio.wait_for(proc.stdout.readline(), timeout=10)
        if line.strip() != b"READY":
            raise RuntimeError(f"modlet server did not start: {line!r}")
        if transport == "tcp":
            client = AsyncModbusTcpClient(
                "127.0.0.1", port=client_port, timeout=2, retries=0
            )
        else:
            client = AsyncModbusSerialClient(
                client_port,
                framer=FramerType.RTU,
                baudrate=BAUD,
                timeout=2,
                retries=0,
            )
        await client.connect()
        if not client.connected:
            raise RuntimeError("pymodbus client did not connect")
        await run_pymodbus_suite(client, f"pymodbus {transport} client")
        client.close()
        client = None
        code = await asyncio.wait_for(proc.wait(), timeout=10)
        errors = (await proc.stderr.read()).decode(errors="replace")
        if code != 0:
            raise RuntimeError(f"modlet server failed ({code}): {errors}")
    finally:
        if client is not None:
            client.close()
        await stop_async(proc)


async def main():
    harness = Path(sys.argv[1] if len(sys.argv) > 1 else "build/modlet_interop")
    harness = str(harness.resolve())
    if not Path(harness).is_file():
        raise SystemExit(f"interop harness not found: {harness}")
    if shutil.which("socat") is None:
        raise SystemExit("socat is required for the RTU scenarios")

    port = free_port()
    await modlet_client_against_pymodbus(harness, "tcp", port)
    print("interop: 1/4 modlet client -> pymodbus server over tcp")
    port = free_port()
    await pymodbus_client_against_modlet(harness, "tcp", port, port)
    print("interop: 2/4 pymodbus client -> modlet server over tcp")

    root = Path(tempfile.mkdtemp(prefix="modlet-interop-"))
    try:
        relay, first, second = serial_pair(root)
        try:
            await modlet_client_against_pymodbus(harness, "serial", first, second)
        finally:
            stop_sync(relay)
        print("interop: 3/4 modlet client -> pymodbus server over rtu")
        relay, first, second = serial_pair(root)
        try:
            await pymodbus_client_against_modlet(harness, "serial", first, second)
        finally:
            stop_sync(relay)
        print("interop: 4/4 pymodbus client -> modlet server over rtu")
    finally:
        shutil.rmtree(root, ignore_errors=True)
    print("interop: 4/4 scenarios passed")


if __name__ == "__main__":
    asyncio.run(main())
