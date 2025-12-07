import socket

HOST = "0.0.0.0"
PORT = 5000  # choisis ton port

server_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
server_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)  # <<< IMPORTANT
server_socket.bind((HOST, PORT))
server_socket.listen(5)

print(f"Serveur en ecoute sur {HOST}:{PORT}")
