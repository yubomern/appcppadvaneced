import  os 

print(os.getcwd())

# client_tk.py
# Python 3.x
# Simple Tkinter GUI that connects to server, sends text, receives reply, and can send a file name or file contents.
import socket
import threading
import tkinter as tk
from tkinter import scrolledtext, filedialog, messagebox

SERVER_HOST = '127.0.0.1'
SERVER_PORT = 8089
BUFFER = 4096

class ClientApp:
    def __init__(self, root):
        self.root = root
        root.title("Simple Socket Client")

        frame = tk.Frame(root)
        frame.pack(padx=8, pady=8)

        tk.Label(frame, text="Server:").grid(row=0, column=0, sticky="w")
        self.host_entry = tk.Entry(frame, width=20)
        self.host_entry.insert(0, SERVER_HOST)
        self.host_entry.grid(row=0, column=1)

        tk.Label(frame, text="Port:").grid(row=0, column=2, sticky="w")
        self.port_entry = tk.Entry(frame, width=6)
        self.port_entry.insert(0, str(SERVER_PORT))
        self.port_entry.grid(row=0, column=3)

        self.connect_btn = tk.Button(frame, text="Connect", command=self.connect)
        self.connect_btn.grid(row=0, column=4, padx=6)

        self.msg_entry = tk.Entry(frame, width=50)
        self.msg_entry.grid(row=1, column=0, columnspan=4, pady=6)
        self.send_btn = tk.Button(frame, text="Send", command=self.send_text)
        self.send_btn.grid(row=1, column=4)

        self.send_file_btn = tk.Button(frame, text="Send File (name)", command=self.send_file_name)
        self.send_file_btn.grid(row=2, column=0, pady=6)

        self.send_file_contents_btn = tk.Button(frame, text="Send File (contents)", command=self.send_file_contents)
        self.send_file_contents_btn.grid(row=2, column=1, pady=6)

        self.log = scrolledtext.ScrolledText(root, state='disabled', width=80, height=20)
        self.log.pack(padx=8, pady=8)

        self.sock = None
        self.lock = threading.Lock()

    def log_msg(self, s):
        self.log.config(state='normal')
        self.log.insert(tk.END, s + "\n")
        self.log.see(tk.END)
        self.log.config(state='disabled')

    def connect(self):
        host = self.host_entry.get()
        port = int(self.port_entry.get())
        def worker():
            try:
                with self.lock:
                    self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                    self.sock.settimeout(5.0)
                    self.sock.connect((host, port))
                self.log_msg(f"Connected to {host}:{port}")
                # start reader thread for responses
                threading.Thread(target=self.receiver_thread, daemon=True).start()
            except Exception as e:
                self.log_msg(f"Connect error: {e}")
                with self.lock:
                    if self.sock:
                        self.sock.close()
                        self.sock = None
        threading.Thread(target=worker, daemon=True).start()

    def send_text(self):
        msg = self.msg_entry.get()
        if not msg:
            return
        threading.Thread(target=self._send, args=(msg,), daemon=True).start()

    def send_file_name(self):
        file = filedialog.askopenfilename()
        if not file:
            return
        # just send filename string
        threading.Thread(target=self._send, args=(f"FILENAME:{file}",), daemon=True).start()

    def send_file_contents(self):
        file = filedialog.askopenfilename()
        if not file:
            return
        try:
            with open(file, 'rb') as f:
                data = f.read()
            # caution: large files will be read entirely. For production, stream in chunks.
            # We'll prefix with a header to indicate binary:
            threaded = threading.Thread(target=self._send_bytes, args=(b"BINARY:" + data,), daemon=True)
            threaded.start()
        except Exception as e:
            messagebox.showerror("Error", str(e))

    def _send(self, text):
        try:
            with self.lock:
                if not self.sock:
                    self.log_msg("Not connected")
                    return
                self.sock.sendall(text.encode('utf-8'))
            self.log_msg("Sent: " + text)
        except Exception as e:
            self.log_msg("Send error: " + str(e))

    def _send_bytes(self, payload: bytes):
        try:
            with self.lock:
                if not self.sock:
                    self.log_msg("Not connected")
                    return
                self.sock.sendall(payload)
            self.log_msg(f"Sent bytes: {len(payload)}")
        except Exception as e:
            self.log_msg("Send error: " + str(e))

    def receiver_thread(self):
        while True:
            try:
                with self.lock:
                    if not self.sock:
                        self.log_msg("Receiver: socket went None; exiting")
                        break
                    data = self.sock.recv(BUFFER)
                if not data:
                    self.log_msg("Server closed connection")
                    with self.lock:
                        if self.sock:
                            self.sock.close()
                            self.sock = None
                    break
                try:
                    text = data.decode('utf-8')
                    self.log_msg("Recv: " + text)
                except Exception:
                    self.log_msg(f"Recv bytes: {len(data)}")
            except Exception as e:
                self.log_msg("Receiver error: " + str(e))
                break

if __name__ == "__main__":
    root = tk.Tk()
    app = ClientApp(root)
    root.mainloop()
