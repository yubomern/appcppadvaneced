# client_gui_rabbit.py
import socket, threading, tkinter as tk, pika

SERVER = ("127.0.0.1", 5000)
RABBITMQ = "localhost"

class ClientApp:
    def __init__(self, root):
        self.root = root
        root.title("Python Client + RabbitMQ")
        self.text = tk.Text(root, width=80, height=20)
        self.text.pack()
        self.btn = tk.Button(root, text="Connect", command=self.connect)
        self.btn.pack()
        self.running = False

    def log(self, msg):
        self.text.insert(tk.END, msg + "\n")
        self.text.see(tk.END)

    def connect(self):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.connect(SERVER)
        self.running = True
        self.log("Connected to server")
        threading.Thread(target=self.receive_thread, daemon=True).start()

        # RabbitMQ setup
        self.rabbit = pika.BlockingConnection(pika.ConnectionParameters(RABBITMQ))
        self.ch = self.rabbit.channel()
        self.ch.queue_declare(queue='gui_queue')

    def receive_thread(self):
        while self.running:
            try:
                data = self.sock.recv(1024)
                if not data: break
                msg = data.decode()
                self.log("From C++: " + msg)
                self.ch.basic_publish(exchange='', routing_key='gui_queue', body=msg)
            except Exception as e:
                self.log(f"Error: {e}")
                break

root = tk.Tk()
app = ClientApp(root)
root.mainloop()
