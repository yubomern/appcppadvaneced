# ================= mqtt_logger.py =================
import socket, threading, tkinter as tk
from datetime import datetime

class LoggerApp:
    def __init__(self):
        self.root = tk.Tk()
        self.root.title("MQTT Logger")
        self.text = tk.Text(self.root, width=90, height=30, bg="#101010", fg="lime")
        self.text.pack()
        threading.Thread(target=self.start_server, daemon=True).start()
        self.root.mainloop()

    def start_server(self):
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.bind(("127.0.0.1", 5050))
        s.listen(5)
        while True:
            conn, _ = s.accept()
            data = conn.recv(1024)
            if data:
                msg = f"[{datetime.now().strftime('%H:%M:%S')}] {data.decode()}\n"
                self.text.insert(tk.END, msg)
                self.text.see(tk.END)
            conn.close()

if __name__ == "__main__":
    LoggerApp()
