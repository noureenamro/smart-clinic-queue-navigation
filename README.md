# Smart Clinic Queue Management and Indoor Navigation System

## Team Members

- Noureen Amr Ahmed — 25030429
- Yara Hamed Mustafa — 25030122
- Farah Yasser El Shabrawy — 25030412
- Noura Yasser El Shabrawy — 25030413
- Mohammed Hani Samir — 25030537

## Project Overview

A C++ backend for clinic appointment booking, priority-ordered patient
lists, and indoor navigation. A website is included as a bonus interface.

The system uses a priority queue to order patients by category and
Dijkstra's algorithm to calculate routes on a hospital graph.

## Requirements

- Windows and Visual Studio with C++20 support and the v145 toolset
- cpp-httplib (`httplib.h`)
- nlohmann/json (`nlohmann/json.hpp`)
- A web browser

The C++ libraries must be available in the compiler's include paths.

## How to Run

1. Keep the `web_new` folder alongside the Visual Studio project files.
2. Open the Visual Studio solution file.
3. Build and run the project.
4. Keep the console window open and visit http://localhost:8084/ in a browser.

If the server cannot find `web_new`, check the project's working directory
in Visual Studio.

## Notes

- Bookings are stored in memory and are cleared when the server stops.
- Doctor login and symptom categories are for demonstration only.
- The system does not provide medical advice.