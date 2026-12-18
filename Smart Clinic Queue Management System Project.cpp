#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <map>
#include <utility>
#include <tuple>
#include <limits>
#include <algorithm>
#include <functional>
#include <mutex>
#include <ctime>

#include <httplib.h>
#include <nlohmann/json.hpp>

using namespace std;
using json = nlohmann::json;

// ====================================
// Hospital data
// ====================================

struct Clinic {
    int id;
    string name;
    int locationId;
};

struct Doctor {
    int id;
    string name;
    int clinicId;
};

struct Patient {
    string name;
    int clinicId = 0;
    int doctorId = 0;
    string date;
    string appointment;
    vector<string> symptoms;
    int priority = 0;
    int bookingNumber = 0;
};

// ====================================
// Appointment times
// ====================================

vector<string> getAppointmentTimes() {
    return {
        "09:00 AM",
        "09:15 AM",
        "09:30 AM",
        "09:45 AM",
        "10:00 AM",
        "10:15 AM",
        "10:30 AM",
        "10:45 AM",
        "11:00 AM",
        "11:15 AM",
        "11:30 AM",
        "11:45 AM"
    };
}

bool isValidAppointment(const string& appointment) {
    vector<string> times = getAppointmentTimes();

    return find(
        times.begin(),
        times.end(),
        appointment
    ) != times.end();
}

// ====================================
// Date validation
// ====================================

// Date format: YYYY-MM-DD
// Sunday = 0, Monday = 1, ..., Saturday = 6.
// Returns -1 if invalid.

int getWeekDay(const string& date) {
    if (
        date.size() != 10 ||
        date[4] != '-' ||
        date[7] != '-'
        ) {
        return -1;
    }

    for (size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) {
            continue;
        }

        if (date[i] < '0' || date[i] > '9') {
            return -1;
        }
    }

    int year = stoi(date.substr(0, 4));
    int month = stoi(date.substr(5, 2));
    int day = stoi(date.substr(8, 2));

    if (
        year < 1900 ||
        month < 1 || month > 12 ||
        day < 1 || day > 31
        ) {
        return -1;
    }

    tm dateInfo = {};

    dateInfo.tm_year = year - 1900;
    dateInfo.tm_mon = month - 1;
    dateInfo.tm_mday = day;
    dateInfo.tm_hour = 12;
    dateInfo.tm_isdst = -1;

    if (mktime(&dateInfo) == static_cast<time_t>(-1)) {
        return -1;
    }

    if (
        dateInfo.tm_year != year - 1900 ||
        dateInfo.tm_mon != month - 1 ||
        dateInfo.tm_mday != day
        ) {
        return -1;
    }

    return dateInfo.tm_wday;
}

// Today's date using the server computer's local time.

string getTodayDate() {
    time_t now = time(nullptr);
    tm localDate = {};

#ifdef _WIN32
    localtime_s(&localDate, &now);
#else
    localtime_r(&now, &localDate);
#endif

    char buffer[11];

    strftime(
        buffer,
        sizeof(buffer),
        "%Y-%m-%d",
        &localDate
    );

    return string(buffer);
}

// ====================================
// Doctor working days
// ====================================

bool isDoctorAvailable(int doctorId, int weekDay) {
    // Friday is closed.
    if (weekDay == 5) {
        return false;
    }

    switch (doctorId) {
        // Saturday, Monday, Wednesday
    case 101:
    case 102:
    case 103:
    case 107:
    case 109:
        return weekDay == 6 ||
            weekDay == 1 ||
            weekDay == 3;

        // Sunday, Tuesday, Thursday
    case 104:
    case 105:
    case 106:
    case 108:
    case 110:
        return weekDay == 0 ||
            weekDay == 2 ||
            weekDay == 4;

    default:
        return false;
    }
}

// ====================================
// Symptoms by clinic
// ====================================

bool isSymptomAllowedForClinic(
    int clinicId,
    const string& symptom
) {
    const vector<string> generalSymptoms = {
        "headache",
        "fever",
        "dizziness"
    };

    if (
        find(
            generalSymptoms.begin(),
            generalSymptoms.end(),
            symptom
        ) != generalSymptoms.end()
        ) {
        return true;
    }

    vector<string> clinicSymptoms;

    switch (clinicId) {
    case 1: // Heart
        clinicSymptoms = {
            "chest_pain",
            "breathing_difficulty",
            "palpitations"
        };
        break;

    case 2: // Bones
        clinicSymptoms = {
            "joint_pain",
            "back_pain",
            "mild_muscle_pain",
            "swelling"
        };
        break;

    case 3: // Children
        clinicSymptoms = {
            "cough",
            "runny_nose",
            "vomiting"
        };
        break;

    case 4: // Eye
        clinicSymptoms = {
            "eye_redness",
            "eye_itching",
            "eye_pain",
            "blurred_vision"
        };
        break;

    case 5: // Dental
        clinicSymptoms = {
            "toothache",
            "gum_pain",
            "gum_swelling",
            "tooth_sensitivity"
        };
        break;

    default:
        return false;
    }

    return find(
        clinicSymptoms.begin(),
        clinicSymptoms.end(),
        symptom
    ) != clinicSymptoms.end();
}

int calculatePriority(const vector<string>& symptoms) {
    bool hasModerateSymptom = false;

    for (const string& symptom : symptoms) {
        if (
            symptom == "chest_pain" ||
            symptom == "breathing_difficulty" ||
            symptom == "swelling" ||
            symptom == "vomiting" ||
            symptom == "blurred_vision" ||
            symptom == "gum_swelling"
            ) {
            return 3;
        }

        if (
            symptom == "fever" ||
            symptom == "dizziness" ||
            symptom == "palpitations" ||
            symptom == "joint_pain" ||
            symptom == "back_pain" ||
            symptom == "eye_pain" ||
            symptom == "toothache" ||
            symptom == "gum_pain"
            ) {
            hasModerateSymptom = true;
        }
    }

    return hasModerateSymptom ? 2 : 1;
}

string getPriorityName(int priority) {
    if (priority == 3) {
        return "Emergency";
    }

    if (priority == 2) {
        return "Moderate";
    }

    return "Normal";
}

// ====================================
// Patient priority queue
// ====================================

struct PatientCompare {
    bool operator()(
        const Patient& first,
        const Patient& second
        ) const {
        if (first.priority != second.priority) {
            return first.priority < second.priority;
        }

        return first.bookingNumber > second.bookingNumber;
    }
};

using PatientQueue = priority_queue<
    Patient,
    vector<Patient>,
    PatientCompare
>;

// doctorId, date, appointment
using QueueKey = tuple<int, string, string>;
using HospitalQueues = map<QueueKey, PatientQueue>;

// ====================================
// Hospital map
// ====================================

struct Location {
    int id;
    string name;
    int x;
    int y;
};

struct Edge {
    int destination;
    int distance;
};

struct HospitalGraph {
    vector<Location> locations;
    vector<vector<Edge>> connections;
};

void addConnection(
    HospitalGraph& graph,
    int from,
    int to,
    int distance
) {
    graph.connections[from].push_back({ to, distance });
    graph.connections[to].push_back({ from, distance });
}

HospitalGraph createHospitalGraph() {
    HospitalGraph graph;

    graph.locations = {
        { 0, "Main Entrance",      80, 450 },
        { 1, "Entrance Junction", 250, 450 },
        { 2, "Reception",         250, 320 },
        { 3, "Clinics Junction",  420, 450 },
        { 4, "Heart Clinic",      320, 340 },
        { 5, "Bones Clinic",      560, 450 },
        { 6, "Children Clinic",   120, 320 },
        { 7, "Eye Clinic",        280, 200 },
        { 8, "Dental Clinic",     560, 200 },
        { 9, "Upper Junction",    420, 200 }
    };

    graph.connections.resize(graph.locations.size());

    addConnection(graph, 0, 1, 150);
    addConnection(graph, 1, 2, 200);
    addConnection(graph, 1, 3, 150);
    addConnection(graph, 1, 6, 200);
    addConnection(graph, 3, 4, 200);
    addConnection(graph, 3, 5, 200);
    addConnection(graph, 3, 9, 150);
    addConnection(graph, 9, 7, 200);
    addConnection(graph, 9, 8, 200);
    addConnection(graph, 2, 6, 130);
    addConnection(graph, 2, 4, 100);
    addConnection(graph, 4, 7, 150);
    addConnection(graph, 4, 5, 260);
    addConnection(graph, 5, 8, 250);
    addConnection(graph, 6, 7, 220);

    return graph;
}

// ====================================
// Dijkstra shortest path
// ====================================

vector<int> findShortestPath(
    const HospitalGraph& graph,
    int start,
    int destination
) {
    int count = static_cast<int>(graph.locations.size());

    if (
        start < 0 || start >= count ||
        destination < 0 || destination >= count
        ) {
        return {};
    }

    const int infinity = numeric_limits<int>::max();

    vector<int> distances(count, infinity);
    vector<int> previous(count, -1);

    using DistanceNode = pair<int, int>;

    priority_queue<
        DistanceNode,
        vector<DistanceNode>,
        greater<DistanceNode>
    > pending;

    distances[start] = 0;
    pending.push({ 0, start });

    while (!pending.empty()) {
        int currentDistance = pending.top().first;
        int currentNode = pending.top().second;

        pending.pop();

        if (currentDistance != distances[currentNode]) {
            continue;
        }

        if (currentNode == destination) {
            break;
        }

        for (const Edge& edge : graph.connections[currentNode]) {
            int nextNode = edge.destination;
            int newDistance = currentDistance + edge.distance;

            if (newDistance < distances[nextNode]) {
                distances[nextNode] = newDistance;
                previous[nextNode] = currentNode;

                pending.push({ newDistance, nextNode });
            }
        }
    }

    if (distances[destination] == infinity) {
        return {};
    }

    vector<int> path;

    for (
        int node = destination;
        node != -1;
        node = previous[node]
        ) {
        path.push_back(node);
    }

    reverse(path.begin(), path.end());

    return path;
}

int findLocationId(
    const HospitalGraph& graph,
    const string& input
) {
    for (const Location& location : graph.locations) {
        if (input == to_string(location.id)) {
            return location.id;
        }
    }

    return -1;
}

// ====================================
// Main
// ====================================

int main() {
    vector<Clinic> clinics = {
        { 1, "Heart Clinic", 4 },
        { 2, "Bones Clinic", 5 },
        { 3, "Children Clinic", 6 },
        { 4, "Eye Clinic", 7 },
        { 5, "Dental Clinic", 8 }
    };

    vector<Doctor> doctors = {
        { 101, "Ahmed", 1 },
        { 104, "Omar", 1 },
        { 102, "Sara", 2 },
        { 105, "Nour", 2 },
        { 103, "Mohamed", 3 },
        { 106, "Mariam", 3 },
        { 107, "Youssef", 4 },
        { 108, "Salma", 4 },
        { 109, "Ali", 5 },
        { 110, "Hala", 5 }
    };

    HospitalQueues queues;
    map<QueueKey, bool> bookedSlots;

    int nextBookingNumber = 1;

    mutex bookingMutex;

    HospitalGraph graph = createHospitalGraph();

    httplib::Server server;

    // ====================================
    // CORS: local demonstration only
    // ====================================

    server.set_pre_routing_handler(
        [](
            const httplib::Request& request,
            httplib::Response& response
            ) {
                response.set_header(
                    "Access-Control-Allow-Origin",
                    "*"
                );

                response.set_header(
                    "Access-Control-Allow-Methods",
                    "GET, POST, OPTIONS"
                );

                response.set_header(
                    "Access-Control-Allow-Headers",
                    "Content-Type"
                );

                if (request.method == "OPTIONS") {
                    response.status = 204;

                    return httplib::Server::HandlerResponse::Handled;
                }

                return httplib::Server::HandlerResponse::Unhandled;
        }
    );

    // ====================================
    // Frontend static files
    // ====================================

    if (!server.set_mount_point("/", "./web_new")) {
        cerr << "Could not find the web_new folder.\n";
        cerr << "Check the Working Directory in Visual Studio.\n";
        return 1;
    }

    // ====================================
    // GET /api/clinics
    // ====================================

    server.Get(
        "/api/clinics",
        [&clinics](
            const httplib::Request&,
            httplib::Response& response
            ) {
                json result = json::array();

                for (const Clinic& clinic : clinics) {
                    result.push_back({
                        { "id", clinic.id },
                        { "name", clinic.name },
                        { "locationId", clinic.locationId }
                        });
                }

                response.set_content(
                    result.dump(),
                    "application/json"
                );
        }
    );

    // ====================================
    // GET /api/doctors
    // ====================================

    server.Get(
        "/api/doctors",
        [&doctors](
            const httplib::Request&,
            httplib::Response& response
            ) {
                json result = json::array();

                for (const Doctor& doctor : doctors) {
                    result.push_back({
                        { "id", doctor.id },
                        { "name", doctor.name },
                        { "clinicId", doctor.clinicId }
                        });
                }

                response.set_content(
                    result.dump(),
                    "application/json"
                );
        }
    );

    // ====================================
    // GET /api/availability
    // ====================================

    server.Get(
        "/api/availability",
        [&doctors, &bookedSlots, &bookingMutex](
            const httplib::Request& request,
            httplib::Response& response
            ) {
                if (
                    !request.has_param("doctorId") ||
                    !request.has_param("date")
                    ) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"Doctor ID and date are required"})",
                        "application/json"
                    );

                    return;
                }

                string doctorInput =
                    request.get_param_value("doctorId");

                string date =
                    request.get_param_value("date");

                int doctorId = -1;

                for (const Doctor& doctor : doctors) {
                    if (doctorInput == to_string(doctor.id)) {
                        doctorId = doctor.id;
                        break;
                    }
                }

                if (doctorId == -1) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"Invalid doctor"})",
                        "application/json"
                    );

                    return;
                }

                int weekDay = getWeekDay(date);

                if (weekDay == -1) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"Invalid date. Use YYYY-MM-DD"})",
                        "application/json"
                    );

                    return;
                }

                if (date < getTodayDate()) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"Cannot select a past date"})",
                        "application/json"
                    );

                    return;
                }

                bool doctorWorking =
                    isDoctorAvailable(doctorId, weekDay);

                json slots = json::array();

                {
                    lock_guard<mutex> lock(bookingMutex);

                    for (const string& time : getAppointmentTimes()) {
                        QueueKey key = {
                            doctorId,
                            date,
                            time
                        };

                        bool booked =
                            bookedSlots.find(key) != bookedSlots.end();

                        slots.push_back({
                            { "time", time },
                            { "available", doctorWorking && !booked }
                            });
                    }
                }

                json result = {
                    { "doctorId", doctorId },
                    { "date", date },
                    { "doctorWorking", doctorWorking },
                    { "slots", slots }
                };

                response.set_header(
                    "Cache-Control",
                    "no-store"
                );

                response.set_content(
                    result.dump(),
                    "application/json"
                );
        }
    );

    // ====================================
    // POST /api/bookings
    // ====================================

    server.Post(
        "/api/bookings",
        [
            &clinics,
            &doctors,
            &queues,
            &bookedSlots,
            &nextBookingNumber,
            &bookingMutex
        ](
            const httplib::Request& request,
            httplib::Response& response
            ) {
                try {
                    json data = json::parse(request.body);

                    string name =
                        data.at("name").get<string>();

                    int clinicId =
                        data.at("clinicId").get<int>();

                    int doctorId =
                        data.at("doctorId").get<int>();

                    string date =
                        data.at("date").get<string>();

                    string appointment =
                        data.at("appointment").get<string>();

                    vector<string> symptoms =
                        data.at("symptoms").get<vector<string>>();

                    if (
                        name.find_first_not_of(" \t\r\n") ==
                        string::npos
                        ) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Patient name is required"})",
                            "application/json"
                        );

                        return;
                    }

                    int locationId = -1;

                    for (const Clinic& clinic : clinics) {
                        if (clinic.id == clinicId) {
                            locationId = clinic.locationId;
                            break;
                        }
                    }

                    if (locationId == -1) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Invalid clinic"})",
                            "application/json"
                        );

                        return;
                    }

                    bool validDoctor = false;

                    for (const Doctor& doctor : doctors) {
                        if (
                            doctor.id == doctorId &&
                            doctor.clinicId == clinicId
                            ) {
                            validDoctor = true;
                            break;
                        }
                    }

                    if (!validDoctor) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Invalid doctor for this clinic"})",
                            "application/json"
                        );

                        return;
                    }

                    int weekDay = getWeekDay(date);

                    if (weekDay == -1) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Invalid date. Use YYYY-MM-DD"})",
                            "application/json"
                        );

                        return;
                    }

                    if (date < getTodayDate()) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Cannot book an appointment in the past"})",
                            "application/json"
                        );

                        return;
                    }

                    if (weekDay == 5) {
                        response.status = 409;

                        response.set_content(
                            R"({"error":"Not available: Friday is closed"})",
                            "application/json"
                        );

                        return;
                    }

                    if (!isDoctorAvailable(doctorId, weekDay)) {
                        response.status = 409;

                        response.set_content(
                            R"({"error":"Not available: Doctor does not work on this day"})",
                            "application/json"
                        );

                        return;
                    }

                    if (!isValidAppointment(appointment)) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Invalid appointment time"})",
                            "application/json"
                        );

                        return;
                    }

                    if (symptoms.empty()) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Choose at least one symptom"})",
                            "application/json"
                        );

                        return;
                    }

                    for (const string& symptom : symptoms) {
                        if (!isSymptomAllowedForClinic(
                            clinicId,
                            symptom
                        )) {
                            response.status = 400;

                            json error = {
                                {
                                    "error",
                                    "Symptom is not allowed for this clinic: "
                                    + symptom
                                }
                            };

                            response.set_content(
                                error.dump(),
                                "application/json"
                            );

                            return;
                        }
                    }

                    Patient patient;

                    patient.name = name;
                    patient.clinicId = clinicId;
                    patient.doctorId = doctorId;
                    patient.date = date;
                    patient.appointment = appointment;
                    patient.symptoms = symptoms;
                    patient.priority = calculatePriority(symptoms);

                    {
                        lock_guard<mutex> lock(bookingMutex);

                        QueueKey key = {
                            doctorId,
                            date,
                            appointment
                        };

                        if (bookedSlots.find(key) != bookedSlots.end()) {
                            response.status = 409;

                            response.set_content(
                                R"({"error":"Not available: This time is already booked"})",
                                "application/json"
                            );

                            return;
                        }

                        patient.bookingNumber = nextBookingNumber++;

                        queues[key].push(patient);
                        bookedSlots[key] = true;
                    }

                    json result = {
                        { "message", "Booking confirmed" },
                        { "bookingNumber", patient.bookingNumber },
                        { "name", patient.name },
                        { "clinicId", patient.clinicId },
                        { "doctorId", patient.doctorId },
                        { "date", patient.date },
                        { "appointment", patient.appointment },
                        { "priority", getPriorityName(patient.priority) },
                        { "locationId", locationId }
                    };

                    response.status = 201;

                    response.set_content(
                        result.dump(),
                        "application/json"
                    );
                }
                catch (const json::exception&) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"Invalid or missing booking data"})",
                        "application/json"
                    );
                }
        }
    );

    // ====================================
    // POST /api/doctor/patients
    //
    // doctorId, doctorName, date only.
    // Name and ID are not real authentication.
    // ====================================

    server.Post(
        "/api/doctor/patients",
        [&doctors, &queues, &bookingMutex](
            const httplib::Request& request,
            httplib::Response& response
            ) {
                try {
                    json data = json::parse(request.body);

                    int doctorId =
                        data.at("doctorId").get<int>();

                    string doctorName =
                        data.at("doctorName").get<string>();

                    string date =
                        data.at("date").get<string>();

                    bool validDoctor = false;

                    for (const Doctor& doctor : doctors) {
                        if (
                            doctor.id == doctorId &&
                            doctor.name == doctorName
                            ) {
                            validDoctor = true;
                            break;
                        }
                    }

                    if (!validDoctor) {
                        response.status = 401;

                        response.set_content(
                            R"({"error":"Invalid doctor name or ID"})",
                            "application/json"
                        );

                        return;
                    }

                    if (getWeekDay(date) == -1) {
                        response.status = 400;

                        response.set_content(
                            R"({"error":"Invalid date. Use YYYY-MM-DD"})",
                            "application/json"
                        );

                        return;
                    }

                    PatientQueue dailyPatients;

                    {
                        lock_guard<mutex> lock(bookingMutex);

                        for (
                            const string& appointment :
                            getAppointmentTimes()
                            ) {
                            QueueKey key = {
                                doctorId,
                                date,
                                appointment
                            };

                            auto queueIt = queues.find(key);

                            if (queueIt == queues.end()) {
                                continue;
                            }

                            PatientQueue slotPatients =
                                queueIt->second;

                            while (!slotPatients.empty()) {
                                dailyPatients.push(
                                    slotPatients.top()
                                );

                                slotPatients.pop();
                            }
                        }
                    }

                    json result = json::array();

                    while (!dailyPatients.empty()) {
                        Patient patient = dailyPatients.top();

                        result.push_back({
                            { "bookingNumber", patient.bookingNumber },
                            { "name", patient.name },
                            { "priority", getPriorityName(patient.priority) },
                            { "date", patient.date },
                            { "appointment", patient.appointment },
                            { "symptoms", patient.symptoms }
                            });

                        dailyPatients.pop();
                    }

                    response.set_header(
                        "Cache-Control",
                        "no-store"
                    );

                    response.set_content(
                        result.dump(),
                        "application/json"
                    );
                }
                catch (const json::exception&) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"Invalid or missing doctor data"})",
                        "application/json"
                    );
                }
        }
    );

    // ====================================
    // GET /api/locations
    // ====================================

    server.Get(
        "/api/locations",
        [&graph](
            const httplib::Request&,
            httplib::Response& response
            ) {
                json result = json::array();

                for (const Location& location : graph.locations) {
                    result.push_back({
                        { "id", location.id },
                        { "name", location.name },
                        { "x", location.x },
                        { "y", location.y }
                        });
                }

                response.set_content(
                    result.dump(),
                    "application/json"
                );
        }
    );

    // ====================================
    // GET /api/connections
    // ====================================

    server.Get(
        "/api/connections",
        [&graph](
            const httplib::Request&,
            httplib::Response& response
            ) {
                json result = json::array();

                for (
                    size_t from = 0;
                    from < graph.connections.size();
                    ++from
                    ) {
                    for (const Edge& edge : graph.connections[from]) {
                        if (static_cast<int>(from) < edge.destination) {
                            result.push_back({
                                { "from", static_cast<int>(from) },
                                { "to", edge.destination },
                                { "distance", edge.distance }
                                });
                        }
                    }
                }

                response.set_content(
                    result.dump(),
                    "application/json"
                );
        }
    );

    // ====================================
    // GET /api/route?from=0&to=4
    // ====================================

    server.Get(
        "/api/route",
        [&graph](
            const httplib::Request& request,
            httplib::Response& response
            ) {
                if (
                    !request.has_param("from") ||
                    !request.has_param("to")
                    ) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"From and to are required"})",
                        "application/json"
                    );

                    return;
                }

                string fromInput =
                    request.get_param_value("from");

                string toInput =
                    request.get_param_value("to");

                int start =
                    findLocationId(graph, fromInput);

                int destination =
                    findLocationId(graph, toInput);

                if (start == -1 || destination == -1) {
                    response.status = 400;

                    response.set_content(
                        R"({"error":"Invalid location"})",
                        "application/json"
                    );

                    return;
                }

                vector<int> path =
                    findShortestPath(
                        graph,
                        start,
                        destination
                    );

                if (path.empty()) {
                    response.status = 404;

                    response.set_content(
                        R"({"error":"No route found"})",
                        "application/json"
                    );

                    return;
                }

                json route = json::array();

                for (int node : path) {
                    const Location& location =
                        graph.locations[node];

                    route.push_back({
                        { "id", location.id },
                        { "name", location.name },
                        { "x", location.x },
                        { "y", location.y }
                        });
                }

                json result = {
                    { "from", start },
                    { "to", destination },
                    { "route", route }
                };

                response.set_content(
                    result.dump(),
                    "application/json"
                );
        }
    );

    // ====================================
    // Start server on port 8085
    // ====================================

    cout << "Starting hospital server...\n";
    cout << "Website: http://localhost:8085/\n";
    cout << "Clinics: http://localhost:8085/api/clinics\n";
    cout << "Doctors: http://localhost:8085/api/doctors\n";
    cout << "Locations: http://localhost:8085/api/locations\n";
    cout << "Connections: http://localhost:8085/api/connections\n";
    cout << "Press Ctrl+C to stop the server.\n";

    if (!server.listen("localhost", 8085)) {
        cerr << "Could not start the server on port 8085.\n";
        return 1;
    }

    return 0;
}