"""Main Krita Extension for CSP Studio Mode (Icon Command Bar, Menu, Auto-Layout)."""

from krita import Extension, Krita
from PyQt5.QtCore import QSize, Qt, QTimer
from PyQt5.QtWidgets import QAction, QToolBar

from .csp_theme_layout import apply_csp_layout, apply_csp_theme

# (Tooltip, Krita action id, fallback icon name)
COMMAND_BAR_ITEMS = [
    ("Nuevo (Ctrl+N)", "file_new", "document-new"),
    ("Abrir (Ctrl+O)", "file_open", "document-open"),
    ("Guardar (Ctrl+S)", "file_save", "document-save"),
    (None, None, None),
    ("Deshacer (Ctrl+Z)", "edit_undo", "edit-undo"),
    ("Rehacer (Ctrl+Y)", "edit_redo", "edit-redo"),
    ("Limpiar (Supr)", "clear", "edit-clear"),
    (None, None, None),
    ("Pincel (B)", "KritaShape/KisToolBrush", "krita_tool_freehand"),
    ("Transparente / Goma (C)", "erase_action", "draw-eraser"),
    ("Rellenar (G)", "KritaFill/KisToolFill", "krita_tool_color_fill"),
    ("Cuentagotas (I)", "KritaSelected/KisToolColorSampler", "krita_tool_color_sampler"),
    ("Transformar (Ctrl+T)", "KisToolTransform", "krita_tool_transform"),
    ("Deseleccionar (Ctrl+D)", "deselect", "select-clear"),
    (None, None, None),
    ("Espejo horizontal (H)", "mirror_canvas", "mirrorAxisHorizontal"),
    ("Rotar izquierda", "rotate_canvas_left", "object-rotate-left"),
    ("Rotar derecha", "rotate_canvas_right", "object-rotate-right"),
    ("Restablecer rotación", "reset_canvas_rotation", "view-refresh"),
    ("Mostrar reglas", "view_ruler", "tool_ruler"),
]


class CSPStudioExtension(Extension):
    """Provides Clip Studio Paint icon Command Bar, theme switcher, and auto-layout."""

    def __init__(self, parent):
        super().__init__(parent)
        self._applied_once = False
        self._command_bars = {}

    def setup(self):
        notifier = Krita.instance().notifier()
        notifier.setActive(True)
        notifier.windowCreated.connect(self._on_window_created)

    def _on_window_created(self):
        QTimer.singleShot(800, self._initialize_csp_ui)

    def _initialize_csp_ui(self):
        import traceback
        from pathlib import Path

        try:
            app = Krita.instance()
            win = app.activeWindow()
            if win is None:
                windows = app.windows()
                win = windows[0] if windows else None
            if win is None:
                return
            self._ensure_command_bar(win)
            if not self._applied_once:
                apply_csp_theme("dark")
                apply_csp_layout(app)
                self._applied_once = True
        except Exception:
            try:
                err_path = Path.home() / "AppData" / "Roaming" / "krita" / "csp_studio_error.log"
                err_path.write_text(traceback.format_exc(), encoding="utf-8")
            except Exception:
                pass

    def _ensure_command_bar(self, window):
        qwin = window.qwindow()
        if qwin is None or qwin in self._command_bars:
            return

        toolbar = QToolBar("Barra de Comandos CSP", qwin)
        toolbar.setObjectName("csp_studio_command_bar")
        toolbar.setMovable(False)
        toolbar.setIconSize(QSize(18, 18))
        toolbar.setToolButtonStyle(Qt.ToolButtonIconOnly)

        app = Krita.instance()
        for tooltip, action_id, _icon_name in COMMAND_BAR_ITEMS:
            if tooltip is None:
                toolbar.addSeparator()
                continue

            krita_action = app.action(action_id)
            if krita_action is None:
                continue

            icon = krita_action.icon()
            if icon is not None and not icon.isNull():
                btn_action = QAction(icon, tooltip, toolbar)
            else:
                btn_action = QAction(tooltip.split(" ")[0], toolbar)
            btn_action.setToolTip(tooltip)
            btn_action.triggered.connect(
                lambda _checked, aid=action_id: self._trigger_krita_action(aid)
            )
            toolbar.addAction(btn_action)

        toolbar.addSeparator()
        layout_act = QAction("CSP", toolbar)
        layout_act.setToolTip("Reaplicar interfaz Clip Studio Paint (Ctrl+Alt+Shift+C)")
        layout_act.triggered.connect(self._apply_dark_and_layout)
        toolbar.addAction(layout_act)

        qwin.addToolBar(Qt.TopToolBarArea, toolbar)
        self._command_bars[qwin] = toolbar

    def _trigger_krita_action(self, action_id: str):
        action = Krita.instance().action(action_id)
        if action is not None:
            action.trigger()

    def _apply_dark_and_layout(self):
        apply_csp_theme("dark")
        apply_csp_layout(Krita.instance())

    def _apply_light_and_layout(self):
        apply_csp_theme("light")
        apply_csp_layout(Krita.instance())

    def _restore_krita_theme(self):
        apply_csp_theme("default")

    def _toggle_command_bar(self):
        win = Krita.instance().activeWindow()
        if win is None:
            return
        qwin = win.qwindow()
        bar = self._command_bars.get(qwin)
        if bar is None:
            self._ensure_command_bar(win)
        else:
            bar.setVisible(not bar.isVisible())

    def createActions(self, window):
        menu_path = "tools/scripts"

        act_apply = window.createAction(
            "csp_studio_apply_dark",
            "CSP Studio: Aplicar Interfaz Clip Studio (Oscuro)",
            menu_path,
        )
        act_apply.triggered.connect(self._apply_dark_and_layout)

        act_light = window.createAction(
            "csp_studio_apply_light",
            "CSP Studio: Aplicar Interfaz Clip Studio (Claro)",
            menu_path,
        )
        act_light.triggered.connect(self._apply_light_and_layout)

        act_restore = window.createAction(
            "csp_studio_restore_theme",
            "CSP Studio: Restaurar Tema Original de Krita",
            menu_path,
        )
        act_restore.triggered.connect(self._restore_krita_theme)

        act_bar = window.createAction(
            "csp_studio_toggle_command_bar",
            "CSP Studio: Mostrar/Ocultar Barra de Comandos CSP",
            menu_path,
        )
        act_bar.triggered.connect(self._toggle_command_bar)
