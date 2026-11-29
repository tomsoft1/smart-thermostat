// smart-thermostat-watchdog-v1 relay=0 fallback=0
let seen = Shelly.getComponentStatus("sys").uptime;
Timer.set(5000, true, function () {
  let now = Shelly.getComponentStatus("sys").uptime;
  if (now - seen > 45) Shelly.call("Switch.Set", {id: 0, on: false});
});
