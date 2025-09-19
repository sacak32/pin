def sum_first_column(file_path):
    total = 0
    with open(file_path, 'r') as f:
        for line in f:
            parts = line.strip().split()
            if parts:  # ensure the line isn't empty
                try:
                    total += int(parts[0])
                except ValueError:
                    print(f"Warning: Couldn't convert '{parts[0]}' to int. Skipping.")
    return total

if __name__ == "__main__":
    import sys
    if len(sys.argv) != 2:
        print("Usage: python sum.py <file_path>")
        sys.exit(1)

    file_path = sys.argv[1]
    result = sum_first_column(file_path)
    print(f"Sum of first integers: {result}")