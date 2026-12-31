"""CSP Studio Mode plugin for Krita.

Replicates Clip Studio Paint Pro's 4-column studio interface, deep-charcoal theme,
icon Command Bar, Tool Sliders, 5-column Brush Size, Tool Property, Quick Access,
and 4-corner Intermediate Color mixer inside Krita.
"""

from krita import DockWidgetFactory, DockWidgetFactoryBase, Krita

from .csp_brush_size_docker import CSPBrushSizeDocker
from .csp_extension import CSPStudioExtension
from .csp_intermediate_color_docker import CSPIntermediateColorDocker
from .csp_tool_property_docker import CSPToolPropertyDocker
from .csp_tool_sliders_docker import CSPToolSlidersDocker
from .quick_access_docker import CSPQuickAccessDocker

app = Krita.instance()
app.addExtension(CSPStudioExtension(app))

app.addDockWidgetFactory(
    DockWidgetFactory(
        "csp_studio_tool_sliders",
        DockWidgetFactoryBase.DockLeft,
        CSPToolSlidersDocker,
    )
)

app.addDockWidgetFactory(
    DockWidgetFactory(
        "csp_studio_brush_size",
        DockWidgetFactoryBase.DockLeft,
        CSPBrushSizeDocker,
    )
)

app.addDockWidgetFactory(
    DockWidgetFactory(
        "csp_studio_tool_property",
        DockWidgetFactoryBase.DockLeft,
        CSPToolPropertyDocker,
    )
)

app.addDockWidgetFactory(
    DockWidgetFactory(
        "csp_studio_quick_access",
        DockWidgetFactoryBase.DockLeft,
        CSPQuickAccessDocker,
    )
)

app.addDockWidgetFactory(
    DockWidgetFactory(
        "csp_studio_intermediate_color",
        DockWidgetFactoryBase.DockRight,
        CSPIntermediateColorDocker,
    )
)
