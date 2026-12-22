import MapboxDirections
import UIKit

enum TrafficControlKind: String, CaseIterable {
  case trafficSignal
  case stopSign
  case yieldSign
  case railwayCrossing

  init?(_ kind: RNMBNTrafficControlKind) {
    switch kind {
    case RNMBNTrafficControlSignal: self = .trafficSignal
    case RNMBNTrafficControlStop: self = .stopSign
    case RNMBNTrafficControlYield: self = .yieldSign
    case RNMBNTrafficControlRailway: self = .railwayCrossing
    default: return nil
    }
  }

  static func control(at intersection: Intersection) -> RNMBNTrafficControlKind {
    if intersection.trafficSignal == true { return RNMBNTrafficControlSignal }
    if intersection.railroadCrossing == true { return RNMBNTrafficControlRailway }
    if intersection.stopSign == true { return RNMBNTrafficControlStop }
    if intersection.yieldSign == true { return RNMBNTrafficControlYield }
    return RNMBNTrafficControlNone
  }

  var imageIdentifier: String { "rnmbn-\(rawValue)" }

  var icon: UIImage {
    let size = self == .trafficSignal ? CGSize(width: 20, height: 40) : CGSize(width: 32, height: 32)
    return UIGraphicsImageRenderer(size: size).image { context in
      switch self {
      case .trafficSignal: Self.drawSignal()
      case .stopSign: Self.drawStop()
      case .yieldSign: Self.drawYield()
      case .railwayCrossing: Self.drawRailway(in: context.cgContext)
      }
    }
  }

  private static let red = UIColor(red: 0.86, green: 0.15, blue: 0.15, alpha: 1)
  private static let amber = UIColor(red: 0.98, green: 0.75, blue: 0.14, alpha: 1)
  private static let green = UIColor(red: 0.13, green: 0.77, blue: 0.37, alpha: 1)
  private static let ink = UIColor(red: 0.07, green: 0.09, blue: 0.15, alpha: 1)

  private static func drawSignal() {
    paint(UIBezierPath(roundedRect: CGRect(x: 1, y: 1, width: 18, height: 38), cornerRadius: 6), ink, .white, 2)
    for (index, color) in [red, amber, green].enumerated() {
      color.setFill()
      UIBezierPath(ovalIn: CGRect(x: 5.5, y: 5 + CGFloat(index) * 10.5, width: 9, height: 9)).fill()
    }
  }

  private static func drawStop() {
    let octagon = polygon((0..<8).map { corner in
      let angle = (CGFloat(corner) + 0.5) * .pi / 4
      return CGPoint(x: 16 + 15 * cos(angle), y: 16 + 15 * sin(angle))
    })
    paint(octagon, red, .white, 2)
    let word = NSAttributedString(
      string: "STOP",
      attributes: [.font: UIFont.systemFont(ofSize: 9, weight: .heavy), .foregroundColor: UIColor.white]
    )
    let size = word.size()
    word.draw(at: CGPoint(x: 16 - size.width / 2, y: 16 - size.height / 2))
  }

  private static func drawYield() {
    paint(polygon([CGPoint(x: 3, y: 5), CGPoint(x: 29, y: 5), CGPoint(x: 16, y: 28)]), .white, red, 4)
  }

  private static func drawRailway(in context: CGContext) {
    paint(UIBezierPath(ovalIn: CGRect(x: 1.5, y: 1.5, width: 29, height: 29)), amber, ink, 2)
    context.setStrokeColor(ink.cgColor)
    context.setLineWidth(4)
    context.strokeLineSegments(between: [
      CGPoint(x: 9, y: 9), CGPoint(x: 23, y: 23), CGPoint(x: 23, y: 9), CGPoint(x: 9, y: 23)
    ])
  }

  private static func polygon(_ corners: [CGPoint]) -> UIBezierPath {
    let path = UIBezierPath()
    path.move(to: corners[0])
    corners.dropFirst().forEach(path.addLine(to:))
    path.close()
    path.lineJoinStyle = .round
    return path
  }

  private static func paint(_ path: UIBezierPath, _ fill: UIColor, _ stroke: UIColor, _ width: CGFloat) {
    path.lineWidth = width
    fill.setFill()
    stroke.setStroke()
    path.fill()
    path.stroke()
  }
}
