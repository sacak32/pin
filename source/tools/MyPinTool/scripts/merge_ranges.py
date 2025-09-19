import re

 

shmem = r"^Shared Memory: (0x[0-9a-fA-F]+) - (0x[0-9a-fA-F]+)$"

lock = r"^Lock: (0x[0-9a-fA-F]+)$"

 

def parse_file(file_path):

    l = []

    # Regular expression to match the shared memory format

    pattern = re.compile(shmem)

 

    with open(file_path, 'r') as file:

        for line in file:

            # Remove leading and trailing whitespace from the line

            line = line.strip()

           

            # Check if the line matches the pattern

            m = pattern.match(line)

            # print(line)

            if m:

                l.append((int(m.group(1), 0), int(m.group(2), 0)))

                # print("(addr >= {} && addr <= {}) ||".format(m.group(1), m.group(2)))

 

    # If no match is found, print False

    # print("False")

    return l

 

def merge_ranges(ranges):

    """

    Merges overlapping or adjacent ranges in a list.

 

    Args:

        ranges: A list of tuples, where each tuple represents a range

                (e.g., [(2, 9), (10, 14), (15, 21)]).

 

    Returns:

        A list of merged ranges.

    """

    if not ranges:

        return []

    ranges = list(set(ranges))  # Remove duplicates

    ranges.sort()  # Sort ranges by starting point

    merged = [ranges[0]]

    sum = 0

    for start, end in set(ranges):

        if end - start > 1e8:

            continue

        if end < start:

            continue

        # sum += (end - start + 1)

    for start, end in ranges[1:]:

        if end < start:

            continue

        last_start, last_end = merged[-1]

        if start <= last_end + 0:  # Check for overlap or adjacency

            merged[-1] = (last_start, max(end, last_end))

            sum -= (last_end - last_start + 1)

            sum += (max(end, last_end) - last_start + 1)

        else:

            merged.append((start, end))

            sum += (end - start + 1)

       

    

    for start, end in merged:

        print("(address >= {} && address <= {}) ||".format(hex(start), hex(end)))

       

    print("Total: {}".format(sum/1000000))

 

    return merged

 

# Example usage:

# ranges = [(2, 9), (10, 14), (15, 21)]

# print(merged_ranges)  # Output: [(2, 9), (10, 14), (15, 21)]

# Example usage

file_path = "a.out"

ranges = parse_file(file_path)

merged_ranges = merge_ranges(ranges)
