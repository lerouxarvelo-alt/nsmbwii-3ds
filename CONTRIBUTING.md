# Contributing

Start with [the build guide](docs/BUILDING.md). Run `python3 -B tests/check.py --plan-only` and `python3 -B installer/test.py` before submitting changes. Keep new mechanics separate so other mod authors can enable just what they need. Declare dependencies, hooks and file ownership in the module’s manifest. The [air-brake example](examples/air-brake) is a small starting point.

For gameplay fixes, include the course, starting equipment, Any Item setting and steps to reproduce. Record what you checked on a real 3DS or in an emulator. Use the original 3DS campaign as a regression check whenever a hook is shared. Keep private game data and saves out of contributions.
