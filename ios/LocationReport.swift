import CoreLocation

enum LocationReport {
  private static let matchedLocationMaxDrift: CLLocationDistance = 30

  static func location(matched: CLLocation, raw: CLLocation) -> CLLocation {
    guard CLLocationCoordinate2DIsValid(raw.coordinate), raw.horizontalAccuracy >= 0 else {
      return matched
    }
    let allowed = max(matchedLocationMaxDrift, raw.horizontalAccuracy * 2)
    return matched.distance(from: raw) > allowed ? raw : matched
  }

  static func speedLimitSign(_ limit: Measurement<UnitSpeed>) -> [String: Any]? {
    let unit: UnitSpeed = limit.unit == .milesPerHour ? .milesPerHour : .kilometersPerHour
    let value = limit.converted(to: unit).value
    guard value.isFinite, value > 0, value < 300 else { return nil }
    return ["value": Int(value.rounded()), "unit": unit == .milesPerHour ? "mph" : "km/h"]
  }
}
