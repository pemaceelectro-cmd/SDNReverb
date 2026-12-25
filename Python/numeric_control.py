"""Bounded numeric entry and slider sharing a committed value."""
import math
import tkinter as tk
from tkinter import ttk

class NumericControl(ttk.Frame):
    def __init__(self, parent, variable, lo, hi, decimals=2, command=None, length=120, vertical=False):
        super().__init__(parent)
        self.variable, self.lo, self.hi = variable, lo, hi
        self.decimals, self.command = decimals, command
        self.text = tk.StringVar(value=self.format(variable.get()))
        self.entry = ttk.Entry(self, textvariable=self.text, width=8)
        self.entry.pack(side='top' if vertical else 'right', padx=(0 if vertical else 4,0))
        self.scale = ttk.Scale(self, from_=lo, to=hi, variable=variable,
                               command=self.moved, length=length)
        self.scale.pack(side='top' if vertical else 'left', fill='x', expand=True)
        self.trace = variable.trace_add('write', self.sync)
        self.entry.bind('<Return>', self.commit)
        self.entry.bind('<FocusOut>', self.commit)
        self.entry.bind('<Escape>', self.cancel)
        self.bind('<Destroy>', self.cleanup, add='+')

    def format(self, value):
        return f'{value:.{self.decimals}f}'

    def sync(self, *_):
        self.text.set(self.format(self.variable.get()))

    def moved(self, _):
        self.variable.set(round(self.variable.get(), self.decimals))
        if self.command: self.command()

    def commit(self, event=None):
        try:
            value = float(self.text.get().strip().replace(',', '.').replace('−', '-'))
            if not math.isfinite(value) or not self.lo <= value <= self.hi:
                raise ValueError('Out of range')
        except ValueError:
            self.bell(); self.sync(); return 'break' if event and event.keysym == 'Return' else None
        if value != self.variable.get():
            self.variable.set(value)
            if self.command: self.command()
        self.sync()
        return 'break' if event and event.keysym == 'Return' else None

    def cancel(self, _=None):
        self.sync(); return 'break'

    def cleanup(self, event):
        if event.widget is self:
            self.variable.trace_remove('write', self.trace)
