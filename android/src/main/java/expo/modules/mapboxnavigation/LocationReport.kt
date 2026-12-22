package expo.modules.mapboxnavigation

import com.mapbox.common.location.Location
import kotlin.math.abs

private const val MATCHED_LOCATION_MAX_DRIFT_M = 30.0
private const val RAW_FIX_MAX_AGE_MS = 5_000L

internal fun reportedLocation(
  matched: Location,
  raw: Location?
): Location {
  if (raw == null) return matched
  if (abs(raw.timestamp - matched.timestamp) > RAW_FIX_MAX_AGE_MS) return matched
  val accuracy = raw.horizontalAccuracy ?: return matched
  if (accuracy < 0) return matched
  val distance = FloatArray(1)
  android.location.Location.distanceBetween(
    matched.latitude, matched.longitude, raw.latitude, raw.longitude, distance
  )
  val allowed = maxOf(MATCHED_LOCATION_MAX_DRIFT_M, accuracy * 2)
  return if (distance[0].toDouble() > allowed) raw else matched
}
