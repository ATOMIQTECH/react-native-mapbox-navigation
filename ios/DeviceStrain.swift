import Combine
import Foundation

enum DeviceStrain {
  static var changes: AnyPublisher<Bool, Never> {
    let center = NotificationCenter.default
    return center.publisher(for: ProcessInfo.thermalStateDidChangeNotification)
      .merge(with: center.publisher(for: .NSProcessInfoPowerStateDidChange))
      .map { _ in () }
      .receive(on: DispatchQueue.main)
      .prepend(())
      .map { isStrained }
      .removeDuplicates()
      .eraseToAnyPublisher()
  }

  private static var isStrained: Bool {
    let process = ProcessInfo.processInfo
    return process.isLowPowerModeEnabled || process.thermalState.rawValue >= ProcessInfo.ThermalState.serious.rawValue
  }
}
