package expo.modules.mapboxnavigation

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import android.os.PowerManager
import androidx.core.content.ContextCompat

internal class DeviceStrain(context: Context, onChange: (Boolean) -> Unit) {
  private val context = context.applicationContext
  private val power = this.context.getSystemService(PowerManager::class.java)
  // WARNING: the system can hold a removed heat listener for a while, so stop() must drop this reference to the map.
  private var onChange: ((Boolean) -> Unit)? = onChange
  private var stopListeningForHeat: () -> Unit = {}
  private var isHot = false
  private val powerSaveReceiver = object : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) = report()
  }

  fun start() {
    ContextCompat.registerReceiver(
      context,
      powerSaveReceiver,
      IntentFilter(PowerManager.ACTION_POWER_SAVE_MODE_CHANGED),
      ContextCompat.RECEIVER_NOT_EXPORTED
    )
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
      val listener = PowerManager.OnThermalStatusChangedListener { status ->
        isHot = status >= PowerManager.THERMAL_STATUS_MODERATE
        report()
      }
      power.addThermalStatusListener(context.mainExecutor, listener)
      stopListeningForHeat = { power.removeThermalStatusListener(listener) }
    }
    report()
  }

  fun stop() {
    onChange = null
    context.unregisterReceiver(powerSaveReceiver)
    stopListeningForHeat()
  }

  private fun report() {
    onChange?.invoke(isHot || power.isPowerSaveMode)
  }
}
