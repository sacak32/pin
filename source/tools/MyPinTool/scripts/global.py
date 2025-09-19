with open('a.out', 'r') as file:
    for line in file:
        line = line.strip()
        if "Shared Memory:" in line:
            parts = line.split()
            if len(parts) >= 4:
                x = parts[2]
                y = parts[4]
                print(f"(address >= {x} && address <= {y}) ||")
