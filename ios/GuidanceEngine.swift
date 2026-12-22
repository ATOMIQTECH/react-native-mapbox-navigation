import CoreLocation
import MapboxDirections
import MapboxMaps
import QuartzCore
import UIKit

final class GuidanceEngine {
  private static let acceptedFixAge = -2.0...4.0
  private static let silentManeuvers: Set<ManeuverType> = [.depart, .passNameChange]

  private let handle: OpaquePointer = rnmbn_guidance_create()

  deinit {
    rnmbn_guidance_destroy(handle)
  }

  func setRoute(_ route: Route) {
    let coordinates = route.shape?.coordinates ?? []
    let pairs = coordinates.flatMap { [$0.latitude, $0.longitude] }
    let maneuvers = Self.maneuvers(along: route)
    let intersections = Self.intersections(along: route)
    rnmbn_guidance_set_route(
      handle,
      pairs,
      coordinates.count,
      maneuvers,
      maneuvers.count,
      intersections,
      intersections.count
    )
  }

  var trafficControls: [RNMBNTrafficControl] {
    let count = rnmbn_guidance_traffic_controls(handle, nil, 0)
    return [RNMBNTrafficControl](unsafeUninitializedCapacity: count) { buffer, filled in
      filled = rnmbn_guidance_traffic_controls(handle, buffer.baseAddress, count)
    }
  }

  var nextTrafficControl: RNMBNTrafficControl? {
    var control = RNMBNTrafficControl()
    return rnmbn_guidance_next_traffic_control(handle, &control) ? control : nil
  }

  func addFix(_ location: CLLocation) {
    guard CLLocationCoordinate2DIsValid(location.coordinate) else { return }
    let age = (-location.timestamp.timeIntervalSinceNow).clamped(to: Self.acceptedFixAge)
    rnmbn_guidance_add_fix(
      handle,
      RNMBNFix(
        latitude: location.coordinate.latitude,
        longitude: location.coordinate.longitude,
        speed: max(0, location.speed),
        heading: location.course,
        timestamp: CACurrentMediaTime() - age
      )
    )
  }

  func startCamera(from camera: CameraState) {
    rnmbn_guidance_start_camera(
      handle,
      RNMBNCamera(
        latitude: camera.center.latitude,
        longitude: camera.center.longitude,
        zoom: camera.zoom,
        pitch: camera.pitch,
        bearing: camera.bearing,
        paddingTop: camera.padding.top,
        paddingLeft: camera.padding.left,
        paddingBottom: camera.padding.bottom,
        paddingRight: camera.padding.right
      )
    )
  }

  func advance(
    size: CGSize,
    insets: UIEdgeInsets,
    pitch: Double?,
    zoom: Double?,
    pixelRatio: CGFloat,
    overview: Bool,
    followsCamera: Bool,
    now: CFTimeInterval
  ) -> RNMBNFrame {
    rnmbn_guidance_advance(
      handle,
      RNMBNViewport(
        width: size.width,
        height: size.height,
        insetTop: insets.top,
        insetLeft: insets.left,
        insetBottom: insets.bottom,
        insetRight: insets.right,
        pitchOverride: pitch ?? .nan,
        zoomOverride: zoom ?? .nan,
        pixelRatio: pixelRatio,
        overview: overview,
        followsCamera: followsCamera
      ),
      now
    )
  }

  private static func maneuvers(along route: Route) -> [RNMBNManeuver] {
    var travelled = 0.0
    var maneuvers: [RNMBNManeuver] = []
    for leg in route.legs {
      for step in leg.steps {
        if !silentManeuvers.contains(step.maneuverType) {
          maneuvers.append(
            RNMBNManeuver(
              latitude: step.maneuverLocation.latitude,
              longitude: step.maneuverLocation.longitude,
              expectedDistance: travelled,
              angle: (step.finalHeading ?? 0) - (step.initialHeading ?? step.finalHeading ?? 0),
              isArrival: step.maneuverType == .arrive
            )
          )
        }
        travelled += step.distance
      }
    }
    return maneuvers
  }

  private static func intersections(along route: Route) -> [RNMBNIntersection] {
    var travelled = 0.0
    var intersections: [RNMBNIntersection] = []
    for step in route.legs.flatMap(\.steps) {
      for intersection in step.intersections ?? [] {
        intersections.append(
          RNMBNIntersection(
            latitude: intersection.location.latitude,
            longitude: intersection.location.longitude,
            stepStart: travelled,
            stepLength: step.distance,
            control: TrafficControlKind.control(at: intersection)
          )
        )
      }
      travelled += step.distance
    }
    return intersections
  }
}
