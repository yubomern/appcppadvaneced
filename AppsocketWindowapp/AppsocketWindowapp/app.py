import tkinter as tk
from tkinter import filedialog, messagebox
import subprocess

class AppGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("Python File Loader GUI")
        self.root.geometry("600x400")

        # Text widget to display file content
        self.text = tk.Text(root, wrap='word')
        self.text.pack(fill='both', expand=True, padx=10, pady=10)

        # Frame for buttons
        btn_frame = tk.Frame(root)
        btn_frame.pack(fill='x', padx=10, pady=5)

        # Load file button
        self.btn_load = tk.Button(btn_frame, text="Load File", command=self.load_file)
        self.btn_load.pack(side='left', padx=5)

        # Run Python script button
        self.btn_run = tk.Button(btn_frame, text="Run Script", command=self.run_script)
        self.btn_run.pack(side='left', padx=5)

    def load_file(self):
        file_path = filedialog.askopenfilename(title="Select a file", filetypes=[("Python Files", "*.py"), ("All Files", "*.*")])
        if file_path:
            try:
                with open(file_path, "r") as f:
                    content = f.read()
                self.text.delete(1.0, tk.END)
                self.text.insert(tk.END, content)
            except Exception as e:
                messagebox.showerror("Error", f"Failed to open file: {e}")

    def run_script(self):
        script_content = self.text.get(1.0, tk.END).strip()
        if script_content:
            try:
                # Save the current text to a temporary file
                temp_file = "temp_script.py"
                with open(temp_file, "w") as f:
                    f.write(script_content)

                # Run the script using subprocess
                result = subprocess.run(["python", temp_file], capture_output=True, text=True)
                output = result.stdout + result.stderr

                # Show output in a message box
                messagebox.showinfo("Script Output", output)
            except Exception as e:
                messagebox.showerror("Error", str(e))
        else:
            messagebox.showwarning("Warning", "No script content to run!")

if __name__ == "__main__":
    root = tk.Tk()
    app = AppGUI(root)
    root.mainloop()
