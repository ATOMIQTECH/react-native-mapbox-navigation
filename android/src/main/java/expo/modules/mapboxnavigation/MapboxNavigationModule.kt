package expo.modules.mapboxnavigation

import expo.modules.kotlin.Promise
import expo.modules.kotlin.modules.Module
import expo.modules.kotlin.modules.ModuleDefinition

class MapboxNavigationModule : Module() {
  companion object {
    val MODULE_EVENT_NAMES = listOf(
      "onLocationChange",
      "onRouteProgressChange",
      "onJourneyDataChange",
      "onRouteChange",
      "onCameraFollowingStateChange",
      "onBannerInstruction",
      "onArrive",
      "onWaypointArrive",
      "onOffRoute",
      "onDestinationPreview",
      "onDestinationChanged",
      "onCancelNavigation",
      "onError",
      "onBottomSheetActionPress"
    )
  }

  private var mute = false
  private var voiceVolume = 1.0
  private var distanceUnit = "metric"
  private var language = "en"

  override fun definition() = ModuleDefinition {
    Name("MapboxNavigationModule")

    Events(*MODULE_EVENT_NAMES.toTypedArray())

    OnCreate {
      MapboxNavigationEventBridge.setEmitter { eventName, payload ->
        sendEvent(eventName, payload)
      }
    }

    OnDestroy {
      MapboxNavigationEventBridge.clearEmitter()
    }

    MODULE_EVENT_NAMES.forEach { eventName ->
      OnStartObserving(eventName) {
        MapboxNavigationEventBridge.startObserving(eventName)
      }
      OnStopObserving(eventName) {
        MapboxNavigationEventBridge.stopObserving(eventName)
      }
    }

    AsyncFunction("setMuted") { muted: Boolean, promise: Promise ->
      this@MapboxNavigationModule.mute = muted
      MapboxAudioGuidanceController.setMuted(muted)
      promise.resolve(null)
    }

    AsyncFunction("setVoiceVolume") { volume: Double, promise: Promise ->
      this@MapboxNavigationModule.voiceVolume = volume
      MapboxAudioGuidanceController.setVoiceVolume(volume)
      promise.resolve(null)
    }

    AsyncFunction("setDistanceUnit") { unit: String, promise: Promise ->
      val normalized = unit.trim().lowercase()
      if (normalized == "metric" || normalized == "imperial") {
        this@MapboxNavigationModule.distanceUnit = normalized
      }
      promise.resolve(null)
    }

    AsyncFunction("setLanguage") { value: String, promise: Promise ->
      val trimmed = value.trim()
      if (trimmed.isNotEmpty()) {
        this@MapboxNavigationModule.language = trimmed
      }
      MapboxAudioGuidanceController.setLanguage(value)
      promise.resolve(null)
    }

    AsyncFunction("getNavigationSettings") { promise: Promise ->
      val isFollowing = NavigationSessionRegistry.isCurrentCameraFollowing()
      promise.resolve(
        mapOf(
          "isNavigating" to NavigationSessionRegistry.isSessionActive(),
          "isCameraFollowing" to isFollowing,
          "isCameraNotFollowing" to !isFollowing,
          "mute" to mute,
          "voiceVolume" to voiceVolume.coerceIn(0.0, 1.0),
          "distanceUnit" to distanceUnit,
          "language" to language
        )
      )
    }

    AsyncFunction("stopNavigation") { promise: Promise ->
      val stopped =
        NavigationSessionRegistry.requestStopCurrent() ||
          MapboxNavigationView.requestStopActiveInstance()
      promise.resolve(stopped)
    }

    AsyncFunction("resumeCameraFollowing") { promise: Promise ->
      val resumed = NavigationSessionRegistry.requestResumeCameraFollowingCurrent()
      promise.resolve(resumed)
    }

    AsyncFunction("advanceToNextWaypoint") { promise: Promise ->
      val advanced = NavigationSessionRegistry.requestAdvanceLegCurrent()
      promise.resolve(advanced)
    }

    View(MapboxNavigationView::class) {
      Events(
        "onLocationChange",
        "onRouteProgressChange",
        "onJourneyDataChange",
        "onRouteChange",
        "onCameraFollowingStateChange",
        "onBannerInstruction",
        "onArrive",
        "onWaypointArrive",
        "onOffRoute",
        "onDestinationPreview",
        "onDestinationChanged",
        "onCancelNavigation",
        "onError",
        "onBottomSheetActionPress"
      )

      Prop("startOrigin") { view: MapboxNavigationView, origin: Map<String, Any>? ->
        view.setStartOrigin(origin)
      }

      Prop("enabled", false) { view: MapboxNavigationView, enabled: Boolean ->
        view.setNavigationEnabled(enabled)
      }

      Prop("destination") { view: MapboxNavigationView, destination: Map<String, Any> ->
        view.setDestination(destination)
      }

      Prop("waypoints") { view: MapboxNavigationView, waypoints: List<Map<String, Any>>? ->
        view.setWaypoints(waypoints)
      }

      Prop("navigationMarkers") { view: MapboxNavigationView, markers: List<Map<String, Any>>? ->
        view.setNavigationMarkers(markers)
      }

      Prop("navigationLines") { view: MapboxNavigationView, lines: List<Map<String, Any>>? ->
        view.setNavigationLines(lines)
      }

      Prop("shouldSimulateRoute", false) { view: MapboxNavigationView, simulate: Boolean ->
        view.setShouldSimulateRoute(simulate)
      }

      Prop("showCancelButton", true) { view: MapboxNavigationView, show: Boolean ->
        view.setShowCancelButton(show)
      }

      Prop("mute", false) { view: MapboxNavigationView, value: Boolean ->
        view.setMute(value)
      }

      Prop("voiceVolume", 1.0) { view: MapboxNavigationView, value: Double ->
        view.setVoiceVolume(value)
      }

      Prop("cameraPitch", Double.NaN) { view: MapboxNavigationView, value: Double ->
        view.setCameraPitch(value)
      }

      Prop("cameraZoom", Double.NaN) { view: MapboxNavigationView, value: Double ->
        view.setCameraZoom(value)
      }

      Prop("cameraMode", "following") { view: MapboxNavigationView, value: String ->
        view.setCameraMode(value)
      }

      Prop("mapStyleUri", "") { view: MapboxNavigationView, value: String ->
        view.setMapStyleUri(value)
      }

      Prop("mapStyleUriDay", "") { view: MapboxNavigationView, value: String ->
        view.setMapStyleUriDay(value)
      }

      Prop("mapStyleUriNight", "") { view: MapboxNavigationView, value: String ->
        view.setMapStyleUriNight(value)
      }

      Prop("uiTheme", "system") { view: MapboxNavigationView, value: String ->
        view.setUiTheme(value)
      }

      Prop("routeAlternatives", false) { view: MapboxNavigationView, value: Boolean ->
        view.setRouteAlternatives(value)
      }

      Prop("showsSpeedLimits", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsSpeedLimits(value)
      }

      Prop("showsWayNameLabel", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsWayNameLabel(value)
      }

      Prop("showsWaypoints", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsWaypoints(value)
      }

      Prop("waypointAdvance") { view: MapboxNavigationView, value: String? ->
        view.setWaypointAdvance(value)
      }

      Prop("showsTripProgress", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsTripProgress(value)
      }

      Prop("showsManeuverView", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsManeuverView(value)
      }

      Prop("showsActionButtons", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsActionButtons(value)
      }

      Prop("showsReportFeedback", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsReportFeedback(value)
      }


      Prop("showsContinuousAlternatives", true) { view: MapboxNavigationView, value: Boolean ->
        view.setShowsContinuousAlternatives(value)
      }

      Prop("usesNightStyleWhileInTunnel", true) { view: MapboxNavigationView, value: Boolean ->
        view.setUsesNightStyleWhileInTunnel(value)
      }

      Prop("routeLineTracksTraversal", false) { view: MapboxNavigationView, value: Boolean ->
        view.setRouteLineTracksTraversal(value)
      }

      Prop("annotatesIntersectionsAlongRoute", false) { view: MapboxNavigationView, value: Boolean ->
        view.setAnnotatesIntersectionsAlongRoute(value)
      }

      Prop("androidActionButtons") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setAndroidActionButtons(value)
      }

      Prop("nativeFloatingButtons") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setNativeFloatingButtons(value)
      }

      Prop("distanceUnit", "metric") { view: MapboxNavigationView, value: String ->
        view.setDistanceUnit(value)
      }

      Prop("language", "") { view: MapboxNavigationView, value: String ->
        view.setLanguage(value)
      }

      Prop("colors") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setColors(value)
      }

      Prop("routeProfile") { view: MapboxNavigationView, value: String? ->
        view.setRouteProfile(value)
      }

      Prop("routeExclusions") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setRouteExclusions(value)
      }

      Prop("vehicle") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setVehicle(value)
      }

      Prop("mapStyleConfig") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setMapStyleConfig(value)
      }

      Prop("locationPuck") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setLocationPuck(value)
      }

      Prop("eventThrottleMs", 0.0) { view: MapboxNavigationView, value: Double ->
        view.setEventThrottleMs(value)
      }

      Prop("cameraPadding") { view: MapboxNavigationView, value: Map<String, Any>? ->
        view.setCameraPadding(value)
      }

      Prop("overlaySheetHeight") { view: MapboxNavigationView, value: Double? ->
        view.setOverlaySheetHeight(value)
      }
      Prop("ornamentBottomMargin") { view: MapboxNavigationView, value: Double? ->
        view.setOrnamentBottomMargin(value)
      }

      Prop("journeyDataEnabled", true) { view: MapboxNavigationView, value: Boolean ->
        view.setJourneyDataEnabled(value)
      }

      Prop("keepAliveWhenDetached", false) { view: MapboxNavigationView, value: Boolean ->
        view.setKeepAliveWhenDetached(value)
      }

      OnViewDestroys { view: MapboxNavigationView ->
        view.destroyFromReact()
      }
    }
  }
}
