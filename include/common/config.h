#pragma once
#include <cstddef>

const int GRID_STEP_MINUTES = 15;
const int MAX_SERVICE_MINUTES = 480;
const int CANCEL_LIMIT_HOURS = 2;
const int ARRIVAL_EARLY_MINUTES = 15;
const int MIN_PASSWORD_LENGTH = 6;
const char* const DEFAULT_CLIENT_CODE = "client123";
const size_t LEGACY_HASH_LENGTH = 64;
const size_t SALT_BYTES = 16;
const size_t DERIVED_KEY_BYTES = 32;
const int PASSWORD_HASH_ITERATIONS = 20000;
const char PASSWORD_HASH_SEPARATOR = '$';

const int DEFAULT_WORK_START = 10 * 60;
const int DEFAULT_WORK_END = 20 * 60;
const int DEFAULT_DAY_OFF = 6;

const int MAX_MANUAL_VISITS = 1000;
const int MIN_VISITS_REASON_LENGTH = 5;
const char* const OWNER_POSITION = "Владелец";

const int BRONZE_VISITS = 5;
const int SILVER_VISITS = 10;
const int GOLD_VISITS = 20;
const int BRONZE_DISCOUNT = 5;
const int SILVER_DISCOUNT = 10;
const int GOLD_DISCOUNT = 15;

const int STANDARD_EXPERIENCE = 3;
const int TOP_EXPERIENCE = 8;
const double JUNIOR_FACTOR = 0.8;
const double STANDARD_FACTOR = 1.0;
const double TOP_FACTOR = 1.3;

const int SUGGESTION_LIMIT = 5;
const int MAX_SEARCH_DAYS = 14;
const int WEIGHT_TIME = 40;
const int WEIGHT_SPEED = 20;
const int WEIGHT_RATING = 15;
const int WEIGHT_NO_GAPS = 15;
const int WEIGHT_PRICE = 10;
const int TIME_TOLERANCE_MINUTES = 6 * 60;

const char* const STATE_FILE_NAME = "barbershop_state.txt";
const char* const LOG_FILE_NAME = "barbershop_log.txt";
const char* const REPORT_FILE_NAME = "barbershop_report.txt";
const int RECENT_EVENTS_LIMIT = 8;

const int MIN_REVIEW_RATING = 1;
const int MAX_REVIEW_RATING = 5;
const int MAX_REVIEW_CHARS = 300;
const int RECENT_REVIEWS_LIMIT = 3;
