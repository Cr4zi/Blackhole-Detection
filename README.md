# Blackhole-Detection
Black Hole detection - (UoH, Communication Networks 2027)

## Setup & Usage

`ns-3.49` is included as a git submodule. Source files in [`src/`](src) are symlinked into `ns-3.49/scratch/simulation/` (ignored inside the submodule by `ns-3.49/scratch/.gitignore`) and built/run automatically via [`run.sh`](run.sh).

```bash
# Clone with the ns-3.49 submodule (shallow)
git clone --depth=1 --recurse-submodules --shallow-submodules git@github.com:Cr4zi/Blackhole-Detection.git

# Or initialize the submodule if already cloned
git submodule update --init --depth=1

# Sync src/ symlinks, configure/build if needed, and run the simulation
./run.sh

# Pass simulation CLI flags directly
./run.sh --topologySize=8 --numBlackholes=2 --crossLinks=true

# Only refresh symlinks in ns-3.49/scratch/simulation/ (e.g., after adding files to src/)
./run.sh --sync-only
```
