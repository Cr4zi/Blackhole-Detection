# Blackhole-Detection
Black Hole detection - (UoH, Communication Networks 2027)

## Setup & Usage

`ns-3.49` is included as a git submodule, and [`src/simulation.cc`](src/simulation.cc) is symlinked into `ns-3.49/scratch/simulation.cc` (ignored inside the submodule by `ns-3.49/scratch/.gitignore`).

```bash
# Initialize the ns-3.49 submodule (if not cloned with --recursive)
git submodule update --init

# Create the symlink into ns-3.49/scratch (needed on a fresh clone)
ln -s ../../src/simulation.cc ns-3.49/scratch/simulation.cc

# Configure, build, and run
cd ns-3.49
./ns3 configure --enable-examples --enable-tests
./ns3 build
./ns3 run scratch/simulation
```
