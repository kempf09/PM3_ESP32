// THROWAWAY: proves that a free Apple account build can write a rowing workout to Apple Health.
import HealthKit
import SwiftUI

@main
struct HealthTestApp: App {
    var body: some Scene { WindowGroup { ContentView() } }
}

struct ContentView: View {
    @State private var status = "Not run yet"
    @State private var busy = false

    var body: some View {
        VStack(spacing: 24) {
            Text("PM3 Health Test").font(.title.bold())
            Text("Writes one test workout: indoor rowing, 2 minutes, 500 m, 10 kcal.")
                .multilineTextAlignment(.center)
            Button("Write test workout") {
                busy = true
                Task {
                    do { status = try await writeWorkout() }
                    catch { status = "FAILED: \(error.localizedDescription)\n\(error as NSError)" }
                    busy = false
                }
            }
            .buttonStyle(.borderedProminent)
            .disabled(busy)
            Text(status).font(.callout.monospaced()).textSelection(.enabled)
        }
        .padding()
    }
}

struct TestError: LocalizedError {
    let errorDescription: String?
}

func writeWorkout() async throws -> String {
    guard HKHealthStore.isHealthDataAvailable() else {
        throw TestError(errorDescription: "Apple Health is not available on this device.")
    }
    let store = HKHealthStore()
    let distance = HKQuantityType(.distanceRowing)
    let energy = HKQuantityType(.activeEnergyBurned)
    let types: Set<HKSampleType> = [.workoutType(), distance, energy]
    try await store.requestAuthorization(toShare: types, read: [])
    for type in types where store.authorizationStatus(for: type) != .sharingAuthorized {
        throw TestError(errorDescription: "No permission to write \(type.identifier). Open Health > your profile > Apps.")
    }

    let end = Date()
    let start = end.addingTimeInterval(-120)
    let config = HKWorkoutConfiguration()
    config.activityType = .rowing
    config.locationType = .indoor

    let builder = HKWorkoutBuilder(healthStore: store, configuration: config, device: .local())
    try await builder.beginCollection(at: start)
    try await builder.addSamples([
        HKQuantitySample(type: distance, quantity: .init(unit: .meter(), doubleValue: 500), start: start, end: end),
        HKQuantitySample(type: energy, quantity: .init(unit: .kilocalorie(), doubleValue: 10), start: start, end: end),
    ])
    try await builder.addMetadata([HKMetadataKeyWorkoutBrandName: "PM3 test"])
    try await builder.endCollection(at: end)
    guard let workout = try await builder.finishWorkout() else {
        throw TestError(errorDescription: "Health returned no workout.")
    }
    return "SAVED at \(workout.endDate.formatted(date: .omitted, time: .standard))"
}
