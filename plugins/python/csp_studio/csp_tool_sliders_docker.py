"""Compact Clip Studio Paint-style Tool Sliders docker (Size + Opacity)."""

from krita import DockWidget, Krita
from PyQt5.QtCore import Qt, QTimer
from PyQt5.QtWidgets import QHBoxLayout, QLabel, QSlider, QVBoxLayout, QWidget


class CSPToolSlidersDocker(DockWidget):
    """Compact 2-slider panel matching Clip Studio Paint's 'Tool Sliders' palette."""

    def __init__(self):
        super().__init__()
        self.setWindowTitle("Tool Sliders")
        self.setObjectName("csp_studio_tool_sliders")
        self._syncing = False
        self._build_ui()

        self._timer = QTimer(self)
        self._timer.setInterval(400)
        self._timer.timeout.connect(self._sync_from_krita)
        self._timer.start()

    def _build_ui(self):
        root = QWidget(self)
        layout = QVBoxLayout(root)
        layout.setContentsMargins(6, 4, 6, 4)
        layout.setSpacing(6)

        # Row 1: Brush Size (px)
        row_size = QHBoxLayout()
        row_size.setSpacing(6)
        self._size_lbl = QLabel("15.0\npx", root)
        self._size_lbl.setFixedWidth(36)
        self._size_lbl.setAlignment(Qt.AlignCenter)
        self._size_lbl.setStyleSheet("font-size: 9px; color: #d8d8d8;")

        self._size_slider = QSlider(Qt.Horizontal, root)
        self._size_slider.setRange(1, 500)
        self._size_slider.setValue(15)
        self._size_slider.valueChanged.connect(self._on_size_changed)

        row_size.addWidget(self._size_lbl)
        row_size.addWidget(self._size_slider, 1)
        layout.addLayout(row_size)

        # Row 2: Opacity (%)
        row_op = QHBoxLayout()
        row_op.setSpacing(6)
        self._op_lbl = QLabel("100\n%", root)
        self._op_lbl.setFixedWidth(36)
        self._op_lbl.setAlignment(Qt.AlignCenter)
        self._op_lbl.setStyleSheet(
            "font-size: 9px; color: #1b1b1b; background-color: #d4b038; "
            "border-radius: 11px; padding: 1px;"
        )

        self._op_slider = QSlider(Qt.Horizontal, root)
        self._op_slider.setRange(1, 100)
        self._op_slider.setValue(100)
        self._op_slider.valueChanged.connect(self._on_opacity_changed)

        row_op.addWidget(self._op_lbl)
        row_op.addWidget(self._op_slider, 1)
        layout.addLayout(row_op)

        self.setWidget(root)

    def _active_view(self):
        win = Krita.instance().activeWindow()
        return win.activeView() if win else None

    def _on_size_changed(self, value: int):
        self._size_lbl.setText(f"{value}.0\npx")
        if self._syncing:
            return
        view = self._active_view()
        if view is not None:
            view.setBrushSize(float(value))

    def _on_opacity_changed(self, value: int):
        self._op_lbl.setText(f"{value}\n%")
        if self._syncing:
            return
        view = self._active_view()
        if view is not None:
            view.setPaintingOpacity(value / 100.0)

    def _sync_from_krita(self):
        view = self._active_view()
        if view is None:
            return
        self._syncing = True
        try:
            s = max(1, min(500, int(round(view.brushSize()))))
            if self._size_slider.value() != s:
                self._size_slider.setValue(s)
                self._size_lbl.setText(f"{s}.0\npx")
            o = max(1, min(100, int(round(view.paintingOpacity() * 100))))
            if self._op_slider.value() != o:
                self._op_slider.setValue(o)
                self._op_lbl.setText(f"{o}\n%")
        except Exception:
            pass
        finally:
            self._syncing = False

    def canvasChanged(self, canvas):
        self._sync_from_krita()
