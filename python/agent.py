import json
import socket
import time

SOCKET_PATH = "/tmp/neuro_sync.sock"

waypoints = [
    {"t": 2.0, "p": 1.0, "v": 0.0, "a": 0.0},
    {"t": 1.5, "p": 2.5, "v": 0.0, "a": 0.0},
    {"t": 2.0, "p": -1.0, "v": 0.0, "a": 0.0},
]

def main():
    client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    client.connect(SOCKET_PATH)

    for wp in waypoints:
        msg = json.dumps(wp) + "\n"
        client.sendall(msg.encode("utf-8"))
        print(f"[python] sent {msg.strip()}")
        time.sleep(1.0)
    time.sleep(3.0)
    client.close()

if __name__ == "__main__":
    main()