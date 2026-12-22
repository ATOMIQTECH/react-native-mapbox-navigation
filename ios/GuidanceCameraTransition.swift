import MapboxMaps
import MapboxNavigationCore

final class GuidanceCameraTransition: CameraStateTransition {
  weak var navigationCamera: NavigationCamera?
  weak var renderer: GuidanceRenderer?
  private(set) weak var mapView: MapView?

  init(_ mapView: MapView) {
    self.mapView = mapView
  }

  func transitionTo(_ cameraOptions: CameraOptions, completion: @escaping () -> Void) {
    let following = navigationCamera?.viewportDataSource.currentNavigationCameraOptions.followingCamera
    renderer?.takeCamera(cameraOptions == following ? .following : .overview)
    completion()
  }

  func update(to cameraOptions: CameraOptions, state: NavigationCameraState) {}

  func cancelPendingTransition() {
    renderer?.releaseCamera()
  }
}
