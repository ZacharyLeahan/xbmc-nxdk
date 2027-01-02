# SPDX-License-Identifier: MIT
import concurrent.futures, ipaddress, socket, sys, time
block = bytes(i % 251 for i in range(8192))
def send(connection):
    with connection:
        connection.settimeout(35)
        for _ in range(256):
            connection.sendall(block)
        print('sent 2097152',flush=True)
if __name__ == '__main__':
    host, console = sys.argv[1:]
    assert ipaddress.ip_address(host).is_private and ipaddress.ip_address(console).is_private
    deadline = time.monotonic()+85
    with socket.socket() as server, concurrent.futures.ThreadPoolExecutor(2) as workers:
        server.bind((host,19895))
        server.listen(2)
        print('ready',flush=True)
        jobs=[]
        while len(jobs)<4:
            server.settimeout(max(.1,deadline-time.monotonic()))
            connection, address=server.accept()
            if address[0] != console:
                connection.close()
                raise ValueError("Unexpected client")
            jobs.append(workers.submit(send,connection))
        for job in jobs:
            job.result(timeout=40)
