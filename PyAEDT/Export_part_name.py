from pyaedt import Maxwell3d
from natsort import natsorted  # Natural sorting library
import itertools

# Set file paths
step_file = r"D:\ZL-Work\NXMX\DIANJIMX\ZPDJNEW.stp"
output_txt = r"D:\ZL-Work\SJ\component_names_sorted.txt"

with Maxwell3d(
        solution_type="Magnetostatic",
        non_graphical=True,
        new_desktop=True,
        close_on_exit=True
) as m3d:
    # Import the STEP file
    m3d.modeler.import_3d_cad(step_file)

    # Get all component names
    all_names = m3d.modeler.object_names

    # Step 1: Group by first letter
    groups = {}
    for name in all_names:
        first_char = name[0].upper()  # Get the first letter and convert to uppercase
        if first_char not in groups:
            groups[first_char] = []
        groups[first_char].append(name)

    # Step 2: Apply natural sorting within each letter group
    sorted_names = []
    for char in sorted(groups.keys()):  # Process each group in alphabetical order
        sorted_names.extend(natsorted(groups[char]))  # Natural sort within the group

    # Write the results
    with open(output_txt, "w", encoding="utf-8") as f:
        for name in sorted_names:
            f.write(name + "\n")
