/**
 * Test weather data in JSON format
 * This file contains a sample JSON response from OpenWeatherMap API
 * for testing purposes.
 */

#ifndef TESTDATA_H
#define TESTDATA_H

// Sample weather data JSON string
const char* TEST_WEATHER_DATA = R"(
{
    "lat": 35.681,
    "lon": 139.7670,
    "timezone": "Asia/Tokyo",
    "timezone_offset": 32400,
    "current": {
        "dt": 1749681000,
        "sunrise": 1749756269,
        "sunset": 1749808638,
        "temp": 15.00,
        "feels_like": 12.34,
        "pressure": 1234,
        "humidity": 12,
        "dew_point": 12.3,
        "uvi": 1.23,
        "clouds": 12,
        "visibility": 12345,
        "wind_speed": 1.2,
        "wind_deg": 12,
        "weather": [
            {
                "id": 123,
                "main": "dummy",
                "description": "dummy",
                "icon": "10d"
            }
        ]
    },
    "hourly": [
        {
            "dt": 1749690000,
            "temp": 16.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "09d"
                }
            ],
            "pop": 0.8
        },
        {
            "dt": 1749690000,
            "temp": 16.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "09d"
                }
            ],
            "pop": 0.8
        },
        {
            "dt": 1749690000,
            "temp": 16.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "09d"
                }
            ],
            "pop": 0.8
        },
        {
            "dt": 1749690000,
            "temp": 16.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "09d"
                }
            ],
            "pop": 0.8
        },
        {
            "dt": 1749700800,
            "temp": 18.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "02d"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749700800,
            "temp": 18.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "02d"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749700800,
            "temp": 18.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "02d"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749711600,
            "temp": 24.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01d"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749711600,
            "temp": 24.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01d"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749711600,
            "temp": 24.00,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01d"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749722400,
            "temp": 23.0,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01n"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749722400,
            "temp": 23.0,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01n"
                }
            ],
            "pop": 0
        },
        {
            "dt": 1749722400,
            "temp": 23.0,
            "feels_like": 12.34,
            "pressure": 1234,
            "humidity": 12,
            "dew_point": 12.3,
            "uvi": 1.23,
            "clouds": 12,
            "visibility": 12345,
            "wind_speed": 1.2,
            "wind_deg": 12,
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01n"
                }
            ],
            "pop": 0
        }
    ],
    "daily": [
        {
            "dt": 1749681000,
            "sunrise": 1749756269,
            "sunset": 1749808638,
            "temp": { "day": 24.0, "min": 16.0, "max": 26.0, "night": 17.0, "eve": 22.0, "morn": 16.5 },
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01d"
                }
            ],
            "pop": 0.1
        },
        {
            "dt": 1749767400,
            "sunrise": 1749842673,
            "sunset": 1749895038,
            "temp": { "day": 22.0, "min": 15.0, "max": 23.0, "night": 16.0, "eve": 20.0, "morn": 15.5 },
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "10d"
                }
            ],
            "pop": 0.7
        },
        {
            "dt": 1749853800,
            "sunrise": 1749929077,
            "sunset": 1749981437,
            "temp": { "day": 19.0, "min": 13.0, "max": 20.0, "night": 14.0, "eve": 17.0, "morn": 13.5 },
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "09d"
                }
            ],
            "pop": 0.9
        },
        {
            "dt": 1749940200,
            "sunrise": 1750015480,
            "sunset": 1750067835,
            "temp": { "day": 21.0, "min": 12.0, "max": 22.0, "night": 13.0, "eve": 19.0, "morn": 12.5 },
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "02d"
                }
            ],
            "pop": 0.2
        },
        {
            "dt": 1750026600,
            "sunrise": 1750101884,
            "sunset": 1750154233,
            "temp": { "day": 25.0, "min": 17.0, "max": 27.0, "night": 18.0, "eve": 23.0, "morn": 17.5 },
            "weather": [
                {
                    "id": 123,
                    "main": "dummy",
                    "description": "dummy",
                    "icon": "01d"
                }
            ],
            "pop": 0.0
        }
    ]
}
)";

#endif // TESTDATA_H
