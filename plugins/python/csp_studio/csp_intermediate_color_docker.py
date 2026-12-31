"""Clip Studio Paint-style Intermediate Color 4-corner bilinear mixer docker."""

from krita import DockWidget, Krita, ManagedColor
from PyQt5.QtCore import QRect, Qt
from PyQt5.QtGui import QColor, QPainter, QPen
from PyQt5.QtWidgets import QVBoxLayout, QWidget

GRID_COLS = 9
GRID_ROWS = 7


class IntermediateColorGrid(QWidget):
    """Interactive 4-corner color interpolation grid matching CSP's Intermediate Color."""

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setMinimumHeight(135)
        self.setToolTip(
            "Clic en la cuadrícula: seleccionar color intermedio.\n"
            "Clic en cualquiera de las 4 esquinas: fijar el color activo en esa esquina."
        )
        # Default 4 corner colors matching CSP's signature pastel-to-vibrant palette
        self._corners = {
            "tl": QColor(140, 120, 235),  # Top-left: violet-blue
            "tr": QColor(240, 225, 165),  # Top-right: warm cream
            "bl": QColor(95, 175, 225),   # Bottom-left: sky blue
            "br": QColor(125, 235, 175),  # Bottom-right: mint green
        }
        self._corner_rects = {}
        self._grid_rect = QRect()

    def _lerp_color(self, tx: float, ty: float) -> QColor:
        tl, tr, bl, br = (
            self._corners["tl"],
            self._corners["tr"],
            self._corners["bl"],
            self._corners["br"],
        )

        def mix(c00, c10, c01, c11):
            top = c00 * (1.0 - tx) + c10 * tx
            bot = c01 * (1.0 - tx) + c11 * tx
            return int(round(top * (1.0 - ty) + bot * ty))

        r = mix(tl.red(), tr.red(), bl.red(), br.red())
        g = mix(tl.green(), tr.green(), bl.green(), br.green())
        b = mix(tl.blue(), tr.blue(), bl.blue(), br.blue())
        return QColor(r, g, b)

    def paintEvent(self, event):
        painter = QPainter(self)
        w = self.width()
        h = self.height()
        pad = 14
        cs = 12  # corner swatch size

        self._corner_rects = {
            "tl": QRect(2, 2, cs, cs),
            "tr": QRect(w - cs - 2, 2, cs, cs),
            "bl": QRect(2, h - cs - 2, cs, cs),
            "br": QRect(w - cs - 2, h - cs - 2, cs, cs),
        }

        gx, gy = pad, pad
        gw = max(10, w - 2 * pad)
        gh = max(10, h - 2 * pad)
        self._grid_rect = QRect(gx, gy, gw, gh)

        cell_w = gw / GRID_COLS
        cell_h = gh / GRID_ROWS

        pen = QPen(QColor("#1c1c1c"))
        pen.setWidth(1)
        painter.setPen(pen)

        for row in range(GRID_ROWS):
            ty = row / max(1, GRID_ROWS - 1)
            for col in range(GRID_COLS):
                tx = col / max(1, GRID_COLS - 1)
                color = self._lerp_color(tx, ty)
                x0 = int(round(gx + col * cell_w))
                y0 = int(round(gy + row * cell_h))
                x1 = int(round(gx + (col + 1) * cell_w))
                y1 = int(round(gy + (row + 1) * cell_h))
                painter.fillRect(x0, y0, x1 - x0, y1 - y0, color)
                painter.drawRect(x0, y0, x1 - x0, y1 - y0)

        # Draw 4 corner swatches
        corner_pen = QPen(QColor("#e0e0e0"))
        corner_pen.setWidth(1)
        painter.setPen(corner_pen)
        for key, rect in self._corner_rects.items():
            painter.fillRect(rect, self._corners[key])
            painter.drawRect(rect)

        painter.end()

    def _active_view(self):
        win = Krita.instance().activeWindow()
        return win.activeView() if win else None

    def _get_krita_fg_qcolor(self):
        view = self._active_view()
        if view is None:
            return None
        try:
            fg = view.foregroundColor()
            canvas = view.canvas()
            return fg.colorForCanvas(canvas)
        except Exception:
            return None

    def _set_krita_fg_qcolor(self, qcolor: QColor):
        view = self._active_view()
        if view is None:
            return
        try:
            mc = ManagedColor("RGBA", "U8", "")
            # Krita RGBA U8 component order is B, G, R, A in 0.0..1.0 floats
            mc.setComponents([
                qcolor.blueF(),
                qcolor.greenF(),
                qcolor.redF(),
                1.0,
            ])
            view.setForeGroundColor(mc)
        except Exception:
            pass

    def mousePressEvent(self, event):
        pos = event.pos()
        # 1. Check if user clicked one of the 4 corner swatches -> assign active color
        for key, rect in self._corner_rects.items():
            if rect.contains(pos):
                fg = self._get_krita_fg_qcolor()
                if fg is not None and fg.isValid():
                    self._corners[key] = fg
                    self.update()
                return

        # 2. Check if user clicked inside the interpolation grid -> pick color
        if self._grid_rect.contains(pos):
            col = int((pos.x() - self._grid_rect.x()) / max(1.0, self._grid_rect.width() / GRID_COLS))
            row = int((pos.y() - self._grid_rect.y()) / max(1.0, self._grid_rect.height() / GRID_ROWS))
            col = max(0, min(GRID_COLS - 1, col))
            row = max(0, min(GRID_ROWS - 1, row))
            tx = col / max(1, GRID_COLS - 1)
            ty = row / max(1, GRID_ROWS - 1)
            picked = self._lerp_color(tx, ty)
            self._set_krita_fg_qcolor(picked)


class CSPIntermediateColorDocker(DockWidget):
    """DockWidget replicating Clip Studio Paint's Intermediate Color mixer."""

    def __init__(self):
        super().__init__()
        self.setWindowTitle("Intermediate Color")
        self.setObjectName("csp_studio_intermediate_color")

        root = QWidget(self)
        layout = QVBoxLayout(root)
        layout.setContentsMargins(3, 3, 3, 3)
        layout.setSpacing(0)
        layout.addWidget(IntermediateColorGrid(root))
        self.setWidget(root)

    def canvasChanged(self, canvas):
        pass
