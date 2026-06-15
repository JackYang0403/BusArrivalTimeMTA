import requests
from datetime import datetime
from dotenv import load_dotenv
import os

load_dotenv()

API_KEY = os.getenv("API")
STOP_ID = "201052"  #ID for S79 Stop hylan

url = "https://bustime.mta.info/api/siri/stop-monitoring.json"
params = {
    "key": API_KEY,
    "MonitoringRef": STOP_ID,
    "version": "2"
}

response = requests.get(url, params=params).json()

server_now_str = response["Siri"]["ServiceDelivery"]["ResponseTimestamp"]
server_now = datetime.fromisoformat(server_now_str)

delivery = response["Siri"]["ServiceDelivery"]["StopMonitoringDelivery"][0]
stop_visits = delivery.get("MonitoredStopVisit", [])

real_time_buses = []

for visit in stop_visits:
    journey = visit["MonitoredVehicleJourney"]
    
    progress_status = journey.get("ProgressStatus", "")
    if "layover" in progress_status or "prevTrip" in progress_status:
        continue 
        
    call = journey.get("MonitoredCall", {})
    expected_time_str = call.get("ExpectedArrivalTime")
    
    if not expected_time_str:
        continue 
        
    # Visual Cleanup
    route_raw = journey.get("PublishedLineName", ["Unknown"])
    route = route_raw[0] if isinstance(route_raw, list) else route_raw
    
    dest_raw = journey.get("DestinationName", ["Unknown"])
    destination = dest_raw[0] if isinstance(dest_raw, list) else dest_raw

    # PASSANGER OCCUPANCY
    occupancy_raw = journey.get("Occupancy", ["Unknown"])
    occupancy = occupancy_raw[0] if isinstance(occupancy_raw, list) else occupancy_raw
    
    # TIME CALC
    expected_time = datetime.fromisoformat(expected_time_str)
    time_diff = expected_time - server_now
    minutes_away = int(time_diff.total_seconds() / 60)
    display_time = "Due" if minutes_away <= 0 else f"{minutes_away} min"

    real_time_buses.append({
        "route": route,
        "destination": destination,
        "minutes_away": display_time,
        "raw_time": expected_time, 
        "passengers": occupancy
    })

real_time_buses.sort(key=lambda x: x["raw_time"])
# print(real_time_buses)

print("--- TOP 3 CLOSEST BUSES ---")
if not real_time_buses:
    print("No active, real-time buses currently heading to this stop.")
else:
    for bus in real_time_buses[:3]:
        print(f"Route: {bus['route']}")
        print(f"Destination: {bus['destination']}")
        print(f"Arrival: {bus['minutes_away']}")
        print(f"Occupancy: {bus['passengers']}")
        print("-" * 30)