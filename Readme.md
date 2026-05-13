# Neuro-Sync

Neuro-Sync is a Software-in-the-Loop (SITL) motion-planning demo that synchronizes a high-latency Python waypoint generator with a low-latency C++ execution engine. The project is designed to show how a slower AI or reinforcement-learning policy can safely drive a fast control loop by buffering commands, synchronizing threads, and interpolating smooth trajectories between sparse updates.

## Project Overview

Modern control systems often face a rate mismatch:

- an upstream planner, policy, or AI model produces commands infrequently and with variable latency
- a downstream controller must execute at a fixed high frequency

Neuro-Sync solves this by bridging two timing domains:

- **Python layer**: simulates a high-latency decision-making or RL agent that emits waypoint targets
- **C++ layer**: runs a simulated **1000 Hz** execution loop that consumes waypoint updates and generates smooth motion commands in real time

The result is a compact systems project combining:

- operating systems concepts
- numerical trajectory generation
- interprocess communication
- real-time loop design

## Technical Features

### 1. 1000 Hz C++ Execution Loop
The core engine runs a simulated 1 ms control cycle in C++. This loop represents a real-time-ish execution path that must remain predictable even when upstream commands arrive irregularly.

### 2. Producer–Consumer Concurrency Model
Neuro-Sync uses two C++ threads:

- **Producer thread**: listens for incoming waypoint messages over a Unix Domain Socket
- **Consumer thread**: runs the 1000 Hz execution loop and applies new trajectories when available

A shared `TrajectoryBuffer` based on `std::deque` is protected with:

- `std::mutex`
- `std::condition_variable`

This provides a classic **Producer–Consumer synchronization pattern**, preventing race conditions while avoiding wasteful busy waiting.

### 3. Quintic Spline Trajectory Generation
Incoming waypoint targets are converted into smooth trajectories using a **quintic polynomial spline**. Rather than jumping directly to each new command, the execution loop interpolates a continuous path over time.

The spline outputs:

- position
- velocity
- acceleration

at every control tick.

### 4. Unix Domain Socket Integration
Python and C++ communicate through a **Unix Domain Socket**, providing a lightweight local IPC mechanism. The Python script serializes waypoints as newline-delimited JSON messages, and the C++ producer thread parses and forwards them into the shared buffer.

This separation keeps network or policy latency off the timing-critical execution path.

## The Math: Why Quintic Splines?

Neuro-Sync uses a 5th-order polynomial of the form:

$$
x(t)=c_0 + c_1 t + c_2 t^2 + c_3 t^3 + c_4 t^4 + c_5 t^5
$$

A quintic spline is used because it has **six coefficients**, which allows the system to satisfy **six boundary constraints**:

- start position
- start velocity
- start acceleration
- end position
- end velocity
- end acceleration

This guarantees **\(C^2\) continuity**, meaning:

- position is continuous
- velocity is continuous
- acceleration is continuous

In practical motion-planning terms, this produces a significantly smoother trajectory than naive waypoint stepping. Instead of abrupt transitions, the controller follows a motion profile with gradual changes in speed and acceleration, which better reflects real actuation and reduces jerk-like behavior.

## Architecture

### Python Agent
The Python script simulates a slower AI or RL policy by sending waypoint commands such as:

```json
{"t": 2.0, "p": 1.0, "v": 0.0, "a": 0.0}