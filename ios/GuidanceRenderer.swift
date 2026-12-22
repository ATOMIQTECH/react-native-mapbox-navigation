import Combine
import CoreLocation
import MapboxDirections
import MapboxMaps
import MapboxNavigationCore
import QuartzCore
import UIKit

@MainActor
final class GuidanceRenderer {
  enum CameraMode {
    case following
    case overview
  }

  private static let routeLineLayers = [
    "com.mapbox.navigation.route_line.main",
    "com.mapbox.navigation.route_line.main.casing",
    "com.mapbox.navigation.route_line.main.restricted_area"
  ]
  private static let smallestMove = 1e-7
  private static let smallestTurn = 0.02
  private static let smallestTrim = 1e-7
  private static let edgeMargin: CGFloat = 20

  private let engine = GuidanceEngine()
  private let vehicle: VehicleLayer
  private let trafficControls: TrafficControlLayer
  private weak var navigationMapView: NavigationMapView?
  private var displayLink: CADisplayLink?
  private var cameraStates: AnyCancellable?
  private var cameraMode: CameraMode?
  private var routeShape: [CLLocationCoordinate2D] = []
  private var drawn: RNMBNFrame?
  private var drawnFraction = -1.0
  private var appearanceRequest = 0

  var pitch: Double?
  var zoom: Double?
  var overviewZoom: Double?
  var trimsTravelledRoute = false
  var showsTopBanner = true
  var showsBottomBanner = true
  var overlaySheetHeight: CGFloat = 0

  var showsTrafficControls: Bool {
    get { trafficControls.isVisible }
    set {
      trafficControls.isVisible = newValue
      drawn = nil
    }
  }

  var upcomingTrafficControl: [String: Any]? {
    guard let control = engine.nextTrafficControl, let kind = TrafficControlKind(control.kind) else { return nil }
    return [
      "type": kind.rawValue,
      "distance": control.distance,
      "latitude": control.latitude,
      "longitude": control.longitude
    ]
  }

  init(navigationMapView: NavigationMapView) {
    self.navigationMapView = navigationMapView
    let mapView = navigationMapView.mapView
    vehicle = VehicleLayer(mapView: mapView, appearance: navigationMapView.puckType)
    trafficControls = TrafficControlLayer(mapView: mapView)

    navigationMapView.routeLineOcclusionFactor = 0
    mapView.location.options.puckType = nil
    mapView.location.dataModel = LocationDataModel(
      location: Empty(completeImmediately: false).eraseToAnyPublisher()
    )

    let transition = GuidanceCameraTransition(mapView)
    transition.navigationCamera = navigationMapView.navigationCamera
    transition.renderer = self
    navigationMapView.navigationCamera.cameraStateTransition.cancelPendingTransition()
    navigationMapView.navigationCamera.cameraStateTransition = transition
    if navigationMapView.navigationCamera.currentCameraState == .following {
      takeCamera(.following)
    }
    cameraStates = navigationMapView.navigationCamera.cameraStates.sink { [weak self] state in
      if state == .idle { self?.releaseCamera() }
    }

    let link = CADisplayLink(target: FrameTarget(self), selector: #selector(FrameTarget.tick(_:)))
    link.preferredFramesPerSecond = mapView.preferredFramesPerSecond
    link.add(to: .main, forMode: .common)
    displayLink = link
  }

  func stop() {
    displayLink?.invalidate()
    displayLink = nil
    cameraStates = nil
    cameraMode = nil
    vehicle.remove()
    trafficControls.remove()
  }

  func setRoute(_ route: Route) {
    let shape = route.shape?.coordinates ?? []
    guard shape != routeShape else { return }
    routeShape = shape
    drawnFraction = -1
    engine.setRoute(route)
    trafficControls.controls = engine.trafficControls
    drawn = nil
  }

  func addFix(_ location: CLLocation) {
    engine.addFix(location)
  }

  func showVehicle(_ appearance: [String: Any]) {
    appearanceRequest += 1
    let request = appearanceRequest
    LocationPuckFactory.shared.resolve(appearance: appearance) { [weak self] resolution in
      guard let self, self.appearanceRequest == request else { return }
      switch resolution {
      case .style(let puckType): self.vehicle.appearance = puckType
      case .hidden: self.vehicle.appearance = nil
      case .sdkDefault: self.vehicle.appearance = .puck2D()
      }
      self.drawn = nil
    }
  }

  func styleDidLoad() {
    trafficControls.styleDidLoad()
    drawn = nil
    drawnFraction = -1
  }

  func takeCamera(_ mode: CameraMode) {
    guard let mapView = navigationMapView?.mapView else { return }
    mapView.camera.cancelAnimations()
    engine.startCamera(from: mapView.mapboxMap.cameraState)
    cameraMode = mode
    drawn = nil
  }

  func releaseCamera() {
    cameraMode = nil
  }

  fileprivate func render(at time: CFTimeInterval) {
    guard let navigationMapView, navigationMapView.window != nil else { return }
    let frame = engine.advance(
      size: navigationMapView.bounds.size,
      insets: insets(of: navigationMapView),
      pitch: pitch,
      zoom: cameraMode == .overview ? overviewZoom : zoom,
      overview: cameraMode == .overview,
      now: time
    )
    guard frame.hasVehicle, hasChanged(frame) else { return }
    drawn = frame

    let coordinate = CLLocationCoordinate2D(latitude: frame.latitude, longitude: frame.longitude)
    vehicle.move(to: coordinate, heading: frame.heading)
    if frame.onRoute {
      trimRoute(to: frame.routeFraction, on: navigationMapView.mapView.mapboxMap)
      trafficControls.draw(passed: frame.passedTrafficControls)
    }
    if cameraMode != nil, frame.hasCamera {
      navigationMapView.mapView.mapboxMap.setCamera(to: options(for: frame.camera))
    }
  }

  private func insets(of view: NavigationMapView) -> UIEdgeInsets {
    let safeArea = view.safeAreaInsets
    var padding = view.viewportPadding
    if !showsTopBanner { padding.top = min(padding.top, Self.edgeMargin) }
    if !showsBottomBanner { padding.bottom = min(padding.bottom, Self.edgeMargin) }
    return UIEdgeInsets(
      top: safeArea.top + padding.top,
      left: safeArea.left + padding.left,
      bottom: max(safeArea.bottom + padding.bottom, overlaySheetHeight),
      right: safeArea.right + padding.right
    )
  }

  private func options(for camera: RNMBNCamera) -> CameraOptions {
    CameraOptions(
      center: CLLocationCoordinate2D(latitude: camera.latitude, longitude: camera.longitude),
      padding: UIEdgeInsets(
        top: camera.paddingTop,
        left: camera.paddingLeft,
        bottom: camera.paddingBottom,
        right: camera.paddingRight
      ),
      zoom: camera.zoom,
      bearing: camera.bearing,
      pitch: camera.pitch
    )
  }

  private func trimRoute(to fraction: Double, on map: MapboxMap) {
    guard trimsTravelledRoute, abs(fraction - drawnFraction) > Self.smallestTrim else { return }
    drawnFraction = fraction
    for layer in Self.routeLineLayers where map.layerExists(withId: layer) {
      try? map.setLayerProperty(for: layer, property: "line-trim-offset", value: [0, fraction])
    }
  }

  private func hasChanged(_ frame: RNMBNFrame) -> Bool {
    guard let drawn else { return true }
    if abs(frame.latitude - drawn.latitude) > Self.smallestMove { return true }
    if abs(frame.longitude - drawn.longitude) > Self.smallestMove { return true }
    if abs(frame.heading - drawn.heading) > Self.smallestTurn { return true }
    guard cameraMode != nil else { return false }
    return abs(frame.camera.latitude - drawn.camera.latitude) > Self.smallestMove
      || abs(frame.camera.longitude - drawn.camera.longitude) > Self.smallestMove
      || abs(frame.camera.zoom - drawn.camera.zoom) > 0.0005
      || abs(frame.camera.pitch - drawn.camera.pitch) > Self.smallestTurn
      || abs(frame.camera.bearing - drawn.camera.bearing) > Self.smallestTurn
      || abs(frame.camera.paddingTop - drawn.camera.paddingTop) > 0.1
      || abs(frame.camera.paddingBottom - drawn.camera.paddingBottom) > 0.1
      || abs(frame.camera.paddingLeft - drawn.camera.paddingLeft) > 0.1
      || abs(frame.camera.paddingRight - drawn.camera.paddingRight) > 0.1
  }
}

@MainActor
private final class FrameTarget: NSObject {
  private weak var renderer: GuidanceRenderer?

  init(_ renderer: GuidanceRenderer) {
    self.renderer = renderer
  }

  @objc
  func tick(_ link: CADisplayLink) {
    guard let renderer else {
      link.invalidate()
      return
    }
    renderer.render(at: link.targetTimestamp)
  }
}
