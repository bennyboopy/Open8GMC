"""Run from repository root with python -m tools.studio."""

import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk

from tools.calibration import SCHEMA
from tools.studio.editor import Editor


class Studio:
    def __init__(self, root):
        self.root = root
        self.editor = Editor()
        self.root.title("Open8GMC Studio · Offline")
        self.root.minsize(640, 340)
        frame = ttk.Frame(root, padding=16)
        frame.pack(fill="both", expand=True)
        toolbar = ttk.Frame(frame)
        toolbar.pack(fill="x")
        for label, action in (("Open", self.open), ("Save As", self.save), ("Undo", self.undo)):
            ttk.Button(toolbar, text=label, command=action).pack(side="left", padx=(0, 6))
        self.parameters = ttk.Combobox(frame, state="readonly", values=[
            f"{number}  {item.key}" for number, item in SCHEMA.items()
        ])
        self.parameters.pack(fill="x", pady=(12, 4))
        self.parameters.current(0)
        self.parameters.bind("<<ComboboxSelected>>", self.refresh)
        self.info = ttk.Label(frame)
        self.info.pack(anchor="w", pady=(0, 8))
        self.grid = ttk.Treeview(frame, show="headings", height=8)
        self.grid.pack(fill="both", expand=True)
        self.grid.bind("<Double-1>", self.edit)
        self.status = ttk.Label(frame)
        self.status.pack(anchor="w", pady=(8, 0))
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        self.refresh()

    def identifier(self):
        return tuple(SCHEMA)[self.parameters.current()]

    def refresh(self, _event=None):
        self.grid.delete(*self.grid.get_children())
        if self.editor.document is None:
            self.status.config(text="Open a schema 1 .o8cal file.")
            return
        identifier = self.identifier()
        parameter = SCHEMA[identifier]
        columns, rows, data = self.editor.grid(identifier)
        changed = self.editor.changed(identifier)
        axis_label = ""
        if parameter.axes:
            row_axis, col_axis = (SCHEMA[axis] for axis in parameter.axes)
            axis_label = f" · Rows {row_axis.key} ({row_axis.unit}) · Columns {col_axis.key} ({col_axis.unit})"
        self.info.config(text=f"{parameter.unit} · {parameter.minimum:g} to {parameter.maximum:g}{axis_label}")
        width = len(data[0])
        self.grid["columns"] = tuple(range(width + bool(rows)))
        self.grid.heading(0, text="Row axis" if rows else str(columns[0] if columns else 1))
        for column in range(width):
            self.grid.heading(column + bool(rows), text=str(columns[column] if columns else column + 1))
        for row, values in enumerate(data):
            cells = [f"{value:.12g}" + (" *" if row * width + col in changed else "")
                     for col, value in enumerate(values)]
            self.grid.insert("", "end", iid=str(row), values=([rows[row]] if rows else []) + cells)
        self.status.config(text="Unsaved changes · * changed cell" if self.editor.dirty
                           else "Double-click a value to edit.")

    def show_error(self, action, exc):
        messagebox.showerror(action, str(exc), parent=self.root)

    def open(self):
        if self.editor.dirty and not messagebox.askyesno("Discard changes?", "Open another file?", parent=self.root):
            return
        path = filedialog.askopenfilename(filetypes=[("Open8GMC calibration", "*.o8cal")])
        if path:
            try:
                self.editor.open(path)
                self.refresh()
            except (OSError, ValueError) as exc:
                self.show_error("Cannot open calibration", exc)

    def save(self):
        if self.editor.document is None:
            return
        path = filedialog.asksaveasfilename(defaultextension=".o8cal",
                                            filetypes=[("Open8GMC calibration", "*.o8cal")])
        if path:
            try:
                self.editor.save_as(path)
                self.refresh()
            except (OSError, ValueError) as exc:
                self.show_error("Cannot save calibration", exc)

    def undo(self):
        self.editor.undo()
        self.refresh()

    def edit(self, event):
        if self.editor.document is None:
            return
        row = self.grid.identify_row(event.y)
        column = self.grid.identify_column(event.x)
        if not row or not column:
            return
        identifier = self.identifier()
        _, rows, values = self.editor.grid(identifier)
        column_index = int(column[1:]) - 1 - bool(rows)
        if not 0 <= column_index < len(values[0]):
            return
        text = simpledialog.askstring("Edit cell", SCHEMA[identifier].unit,
                                      initialvalue=str(values[int(row)][column_index]), parent=self.root)
        if text is not None:
            try:
                self.editor.edit(identifier, int(row) * len(values[0]) + column_index, text)
                self.refresh()
            except ValueError as exc:
                self.show_error("Invalid value", exc)

    def close(self):
        if not self.editor.dirty or messagebox.askyesno("Discard changes?", "Close Studio?", parent=self.root):
            self.root.destroy()


if __name__ == "__main__":
    root = tk.Tk()
    Studio(root)
    root.mainloop()
