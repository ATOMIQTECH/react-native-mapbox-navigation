import MapboxMaps
import MapboxNavigationUIKit
import UIKit

final class EmbeddedNavigationViewController: NavigationViewController {
  var onViewDidAppear: (() -> Void)?
  var extraOrnamentBottomMargin: CGFloat = 0 {
    didSet {
      guard extraOrnamentBottomMargin != oldValue else { return }
      ornamentPlacement = nil
      viewIfLoaded?.setNeedsLayout()
    }
  }

  private struct OrnamentPlacement: Equatable {
    let bounds: CGRect
    let safeArea: UIEdgeInsets
    let bottomBanner: CGRect
    let height: UIUserInterfaceSizeClass
  }

  private var ornamentPlacement: OrnamentPlacement?

  override func viewDidLayoutSubviews() {
    let placement = OrnamentPlacement(
      bounds: navigationView.bounds,
      safeArea: navigationView.safeAreaInsets,
      bottomBanner: navigationView.bottomBannerContainerView.frame,
      height: navigationView.traitCollection.verticalSizeClass
    )
    guard placement != ornamentPlacement else { return }
    ornamentPlacement = placement
    super.viewDidLayoutSubviews()
    guard extraOrnamentBottomMargin > 0 else { return }
    Task { @MainActor [weak self] in
      self?.raiseOrnaments()
    }
  }

  private func raiseOrnaments() {
    guard let mapView = navigationMapView?.mapView else { return }
    var options = mapView.ornaments.options
    options.logo.margins.y += extraOrnamentBottomMargin
    options.attributionButton.margins.y += extraOrnamentBottomMargin
    mapView.ornaments.options = options
  }

  override func dismiss(animated flag: Bool, completion: (() -> Void)? = nil) {
    if presentedViewController != nil {
      super.dismiss(animated: flag, completion: completion)
    } else {
      completion?()
    }
  }

  override func viewDidAppear(_ animated: Bool) {
    super.viewDidAppear(animated)
    onViewDidAppear?()
  }
}

final class EmptyBannerViewController: UIViewController, NavigationComponent {
  private let height: CGFloat

  init(height: CGFloat = 0) {
    self.height = height
    super.init(nibName: nil, bundle: nil)
  }

  required init?(coder: NSCoder) {
    self.height = 0
    super.init(coder: coder)
  }

  override func loadView() {
    let view = UIView()
    view.backgroundColor = .clear
    view.isUserInteractionEnabled = false
    let collapse = view.heightAnchor.constraint(equalToConstant: height)
    collapse.priority = .defaultHigh
    collapse.isActive = true
    self.view = view
  }
}
