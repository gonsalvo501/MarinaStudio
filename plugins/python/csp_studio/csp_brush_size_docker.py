"""Clip Studio Paint-style compact 5-column Brush Size palette docker for Krita."""

import math
from krita import DockWidget, Krita
from PyQt5.QtCore import QSize, Qt
from PyQt5.QtGui import QColor, QPainter, QPen
from PyQt5.QtWidgets import (
    QGridLayout,
    QPushButton,
    QScrollArea,
    QVBoxLayout,
    QWidget,
)

# Exact progression matching Clip Studio Paint's Brush Size palette
CSP_BRUSH_SIZES = [
    8, 10, 12, 15, 17,
    20, 25, 30, 40, 50,
    60, 70, 80, 100, 120,
    150, 170, 200, 250, 300,
    400, 500, 700, 800, 1000,
]


class BrushSizeCircleButton(QPushButton):
    """Compact tile drawing a white circle + px label matching CSP's Brush Size grid."""

    def __init__(self, size_px: float, parent=None):
        super().__init__(parent)
        self.size_px = float(size_px)
        self.setCheckable(True)
        self.setFixedSize(QSize(27, 34))
        self.setToolTip(f"{size_px:g} px")
        self.setStyleSheet(
            "QPushButton { background-color: #1f1f1f; border: 1px solid #2a2a2a; padding: 0; }"
            "QPushButton:hover { background-color: #2f2f2f; }"
            "QPushButton:checked { background-color: #3a608a; border-color: #5b8ec4; }"
        )

    def paintEvent(self, event):
        super().paintEvent(event)
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing, True)

        # Logarithmic scaling from 8..1000 px into 4..20 px visual diameter
        norm = math.log(max(self.size_px, 1.0)) / math.log(1000.0)
        diameter = max(4.0, min(20.0, 2.0 + norm * 18.0))

        cx = self.width() / 2.0
        cy = 11.5

        painter.setPen(Qt.NoPen)
        painter.setBrush(QColor("#f0f0f0"))
        painter.drawEllipse(
            int(round(cx - diameter / 2.0)),
            int(round(cy - diameter / 2.0)),
            int(round(diameter)),
            int(round(diameter)),
        )

        painter.setPen(QPen(QColor("#c8c8c8")))
        font = painter.font()
        font.setPointSize(6)
        painter.setFont(font)
        painter.drawText(0, 22, self.width(), 11, Qt.AlignCenter, f"{self.size_px:g}")
        painter.end()


class CSPBrushSizeDocker(DockWidget):
    """DockWidget replicating Clip Studio Paint's 5-column Brush Size palette."""

    def __init__(self):
        super().__init__()
        self.setWindowTitle("Brush Size")
        self.setObjectName("csp_studio_brush_size")
        self._buttons = []
        self._build_ui()

    def _build_ui(self):
        root = QWidget(self)
        outer = QVBoxLayout(root)
        outer.setContentsMargins(2, 2, 2, 2)
        outer.setSpacing(0)

        scroll = QScrollArea(root)
        scroll.setWidgetResizable(True)
        scroll.setFrameShape(QScrollArea.NoFrame)

        grid_container = QWidget(scroll)
        grid = QGridLayout(grid_container)
        grid.setContentsMargins(2, 2, 2, 2)
        grid.setSpacing(2)

        columns = 5
        for idx, size_px in enumerate(CSP_BRUSH_SIZES):
            btn = BrushSizeCircleButton(size_px, grid_container)
            btn.clicked.connect(
                lambda _checked, s=size_px, b=btn: self._select_size(s, b)
            )
            self._buttons.append(btn)
            grid.addWidget(btn, idx // columns, idx % columns)

        grid.setRowStretch((len(CSP_BRUSH_SIZES) // columns) + 1, 1)
        scroll.setWidget(grid_container)
        outer.addWidget(scroll)
        self.setWidget(root)

    def _active_view(self):
        win = Krita.instance().activeWindow()
        return win.activeView() if win else None

    def _select_size(self, size_px: float, active_btn: BrushSizeCircleButton):
        for btn in self._buttons:
            btn.setChecked(btn is active_btn)
        view = self._active_view()
        if view is not None:
            view.setBrushSize(float(size_px))

    def canvasChanged(self, canvas):
        pass
