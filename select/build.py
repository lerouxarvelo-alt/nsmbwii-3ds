"""Build the dual selector, map overlays and tables together in a private folder."""
import sys,os
from pathlib import Path
import ui,map_ui,routes,events
def build(layout):
    ui.title(layout)
    map_ui.make(layout)
    routes.generate(ui.OUT/'Routes.hpp')
    events.emit(ui.OUT/'EventPoints.hpp')
if __name__=='__main__':
    build(Path(sys.argv[1]))
