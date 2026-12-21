import numpy as np
import pandas as pd

from sklearn.model_selection import train_test_split
from sklearn.tree import DecisionTreeClassifier
from sklearn.metrics import accuracy_score

# -----------------------------
# 1. Generate synthetic data
# -----------------------------

np.random.seed(42)

samples = 5000

hour = np.random.randint(0, 24, samples)
day_of_week = np.random.randint(0, 7, samples)
bay_occupied = np.random.randint(0, 2, samples)
avg_current = np.random.uniform(0, 32, samples)
session_elapsed = np.random.uniform(0, 120, samples)
neighbor_occupied = np.random.randint(0, 2, samples)

# -----------------------------
# 2. Create arrival probability
# -----------------------------

arrival_score = (
    0.35 * (hour >= 17) +
    0.20 * (hour <= 9) +
    0.15 * (day_of_week >= 5) +
    0.15 * (neighbor_occupied == 1) +
    0.10 * (avg_current < 10) +
    0.05 * (session_elapsed < 20)
)

# Add some randomness
arrival_score += np.random.normal(0, 0.08, samples)

# Convert into 0/1 class
arrival = (arrival_score > 0.45).astype(int)

# -----------------------------
# 3. Create DataFrame
# -----------------------------

data = pd.DataFrame({
    "hour": hour,
    "day_of_week": day_of_week,
    "bay_occupied": bay_occupied,
    "avg_current": avg_current,
    "session_elapsed": session_elapsed,
    "neighbor_occupied": neighbor_occupied,
    "arrival": arrival
})

print("\nDataset created:")
print(data.head())

# -----------------------------
# 4. Features and target
# -----------------------------

X = data[
    [
        "hour",
        "day_of_week",
        "bay_occupied",
        "avg_current",
        "session_elapsed",
        "neighbor_occupied"
    ]
]

y = data["arrival"]

# -----------------------------
# 5. Split dataset
# -----------------------------

X_train, X_test, y_train, y_test = train_test_split(
    X,
    y,
    test_size=0.2,
    random_state=42
)

# -----------------------------
# 6. Train lightweight model
# -----------------------------

model = DecisionTreeClassifier(
    max_depth=3,
    random_state=42
)

model.fit(X_train, y_train)

# -----------------------------
# 7. Test model
# -----------------------------

prediction = model.predict(X_test)

accuracy = accuracy_score(y_test, prediction)

print("\n-----------------------------")
print("Edge AI Model Training")
print("-----------------------------")

print("Training samples :", len(X_train))
print("Testing samples  :", len(X_test))
print("Model            : Decision Tree")
print("Maximum depth    : 3")
print("Accuracy         :", round(accuracy * 100, 2), "%")

# -----------------------------
# 8. Show tree rules
# -----------------------------

from sklearn.tree import export_text

rules = export_text(
    model,
    feature_names=list(X.columns)
)

print("\n-----------------------------")
print("MODEL RULES")
print("-----------------------------")

print(rules)

# -----------------------------
# 9. Test some examples
# -----------------------------

test_cases = pd.DataFrame({
    "hour": [8, 12, 18, 22],
    "day_of_week": [1, 2, 5, 6],
    "bay_occupied": [0, 0, 0, 1],
    "avg_current": [5, 15, 4, 20],
    "session_elapsed": [5, 30, 10, 60],
    "neighbor_occupied": [0, 1, 1, 1]
})

test_prediction = model.predict(test_cases)

print("\nExample predictions:")

for i, result in enumerate(test_prediction):
    if result == 1:
        print("Case", i + 1, "-> HIGH ARRIVAL PROBABILITY")
    else:
        print("Case", i + 1, "-> LOW ARRIVAL PROBABILITY")
