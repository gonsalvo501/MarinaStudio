"""Sleek Clip Studio Paint-style Tool Property docker for Krita."""

from krita import DockWidget, Krita
from PyQt5.QtCore import Qt, QTimer
from PyQt5.QtWidgets import (
    QFrame,
    QGridLayout,
    QHBoxLayout,
    QLabel,
    QPushButton,
    QSlider,
    QSpinBox,
    QVBoxLayout,
    QWidget,
)

SUBTOOL_CATEGORIES = [
    ("Pluma", ["ink", "gpen", "pen", "fineliner"]),
    ("Lápiz", ["pencil", "graphite", "charcoal"]),
    ("Pincel", ["paint", "oil", "water", "bristle", "basic"]),
    ("Aerógrafo", ["airbrush", "soft"]),
    ("Goma", ["eraser", "rubber"]),
    ("Mezclar", ["blend", "smudge", "blur", "wet"]),
]


class CSPToolPropertyDocker(DockWidget):
    """Compact Tool Property docker styled after Clip Studio Paint Pro."""

    def __init__(self):
        super().__init__()
        self.setWindowTitle("Tool Property")
        self.setObjectName("csp_studio_tool_property")
        self._syncing = False
        self._build_ui()

        self._timer = QTimer(self)
        self._timer.setInterval(400)
        self._timer.timeout.connect(self._sync_from_krita)
        self._timer.start()

    def _build_ui(self):
        root = QWidget(self)
        layout = QVBoxLayout(root)
        layout.setContentsMargins(6, 5, 6, 5)
        layout.setSpacing(6)

        # Active brush name header (like CSP's Tool Property top banner)
        self._preset_label = QLabel("Brush Preset", root)
        self._preset_label.setStyleSheet(
            "background-color: #1e1e1e; color: #e6e6e6; padding: 4px 6px; "
            "border: 1px solid #353535; border-radius: 2px; font-weight: 600;"
        )
        layout.addWidget(self._preset_label)

        # Compact CSP-style property rows
        self._size_slider, self._size_spin = self._add_prop_row(
            layout, "Brush Size", 1, 1000, 15, self._on_size_changed
        )
        self._opacity_slider, self._opacity_spin = self._add_prop_row(
            layout, "Opacity", 1, 100, 100, self._on_opacity_changed
        )
        self._flow_slider, self._flow_spin = self._add_prop_row(
            layout, "Flow", 1, 100, 100, self._on_flow_changed
        )
        self._rot_slider, self._rot_spin = self._add_prop_row(
            layout, "Angle", 0, 360, 0, self._on_rotation_changed
        )

        # Hairline separator
        sep = QFrame(root)
        sep.setFrameShape(QFrame.HLine)
        sep.setStyleSheet("color: #1a1a1a;")
        layout.addWidget(sep)

        # Quick toggles row
        toggle_row = QHBoxLayout()
        toggle_row.setSpacing(4)
        self._transparent_btn = QPushButton("Transparent (C)", root)
        self._transparent_btn.setCheckable(True)
        self._transparent_btn.clicked.connect(lambda: self._trigger("erase_action"))

        self._mirror_btn = QPushButton("Mirror H", root)
        self._mirror_btn.clicked.connect(lambda: self._trigger("mirror_canvas"))

        toggle_row.addWidget(self._transparent_btn)
        toggle_row.addWidget(self._mirror_btn)
        layout.addLayout(toggle_row)

        # Compact Sub Tool quick-pick grid
        sep2 = QFrame(root)
        sep2.setFrameShape(QFrame.HLine)
        sep2.setStyleSheet("color: #1a1a1a;")
        layout.addWidget(sep2)

        sub_lbl = QLabel("Quick Sub Tool", root)
        sub_lbl.setStyleSheet("color: #9e9e9e; font-size: 10px;")
        layout.addWidget(sub_lbl)

        sub_grid = QGridLayout()
        sub_grid.setSpacing(3)
        for idx, (label, keywords) in enumerate(SUBTOOL_CATEGORIES):
            btn = QPushButton(label, root)
            btn.clicked.connect(
                lambda _checked, kw=keywords, lbl=label: self._pick_preset(kw, lbl)
            )
            sub_grid.addWidget(btn, idx // 3, idx % 3)
        layout.addLayout(sub_grid)

        layout.addStretch(1)
        self.setWidget(root)

    def _add_prop_row(self, parent_layout, label_text, min_v, max_v, init_v, cb):
        container = QVBoxLayout()
        container.setSpacing(2)

        top = QHBoxLayout()
        top.setContentsMargins(0, 0, 0, 0)
        lbl = QLabel(label_text)
        lbl.setStyleSheet("color: #c6c6c6; font-size: 10px;")
        spin = QSpinBox()
        spin.setRange(min_v, max_v)
        spin.setValue(init_v)
        spin.setFixedWidth(56)
        top.addWidget(lbl)
        top.addStretch(1)
        top.addWidget(spin)

        slider = QSlider(Qt.Horizontal)
        slider.setRange(min_v, max_v)
        slider.setValue(init_v)
        slider.valueChanged.connect(spin.setValue)
        spin.valueChanged.connect(slider.setValue)
        slider.valueChanged.connect(cb)

        container.addLayout(top)
        container.addWidget(slider)
        parent_layout.addLayout(container)
        return slider, spin

    def _active_view(self):
        win = Krita.instance().activeWindow()
        return win.activeView() if win else None

    def _trigger(self, action_id: str):
        action = Krita.instance().action(action_id)
        if action is not None:
            action.trigger()

    def _pick_preset(self, keywords, label):
        view = self._active_view()
        if view is None:
            return
        self._trigger("KritaShape/KisToolBrush")
        presets = Krita.instance().resources("preset")
        for kw in keywords:
            for name, preset in presets.items():
                if kw in name.lower():
                    view.setCurrentBrushPreset(preset)
                    self._preset_label.setText(name)
                    return

    def _on_size_changed(self, value: int):
        if self._syncing:
            return
        view = self._active_view()
        if view is not None:
            view.setBrushSize(float(value))

    def _on_opacity_changed(self, value: int):
        if self._syncing:
            return
        view = self._active_view()
        if view is not None:
            view.setPaintingOpacity(value / 100.0)

    def _on_flow_changed(self, value: int):
        if self._syncing:
            return
        view = self._active_view()
        if view is not None:
            view.setPaintingFlow(value / 100.0)

    def _on_rotation_changed(self, value: int):
        if self._syncing:
            return
        view = self._active_view()
        if view is not None:
            try:
                view.setBrushRotation(float(value))
            except Exception:
                pass

    def _sync_from_krita(self):
        view = self._active_view()
        if view is None:
            return
        self._syncing = True
        try:
            preset = view.currentBrushPreset()
            if preset is not None and preset.name():
                self._preset_label.setText(preset.name())

            s = max(1, min(1000, int(round(view.brushSize()))))
            if self._size_slider.value() != s:
                self._size_slider.setValue(s)

            o = max(1, min(100, int(round(view.paintingOpacity() * 100))))
            if self._opacity_slider.value() != o:
                self._opacity_slider.setValue(o)

            f = max(1, min(100, int(round(view.paintingFlow() * 100))))
            if self._flow_slider.value() != f:
                self._flow_slider.setValue(f)

            erase_act = Krita.instance().action("erase_action")
            if erase_act is not None:
                self._transparent_btn.setChecked(erase_act.isChecked())
        except Exception:
            pass
        finally:
            self._syncing = False

    def canvasChanged(self, canvas):
        self._sync_from_krita()
