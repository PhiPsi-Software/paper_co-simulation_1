import logging
import pandas as pd
import pyaedt
import time
import os
import tempfile
import ast

def setup_and_launch_maxwell(numb):

    # Path to the intermediate Excel configuration file
    file_path = r"D:\ZL-Work\SJ\Maxwell.xlsx"
    sheet_name = "Sheet1"

    # Read the Excel file into a DataFrame, assuming the first row contains headers
    df = pd.read_excel(file_path, sheet_name=sheet_name, header=0)

    # Filter the DataFrame into separate DataFrames based on the 'Prefix' column
    df_Import_modeler = df[df['Prefix'] == 'Import_modeler']
    df_material = df[df['Prefix'] == 'Material']
    df_Cut_surface_Coil = df[df['Prefix'] == 'Cut_surface_Coil']
    df_Winding = df[df['Prefix'] == 'Winding']
    df_Mesh = df[df['Prefix'] == 'Mesh']
    df_create_modeler = df[df['Prefix'] == 'Create_modeler']
    df_create_region = df[df['Prefix'] == 'Create_region']
    df_motion = df[df['Prefix'] == 'Motion']
    df_setup = df[df['Prefix'] == 'Setup']
    df_save = df[df['Prefix'] == 'Save']
    df_path = df[df['Prefix'] == 'Path']

    # Extract project folder and filename from the 'Path' entries
    p1_path = df_path['P1'].iloc[0]
    p2_path = df_path['P2'].iloc[0]
    AEDT_VERSION = "2024.1"
    NG_MODE = False  # If False, AEDT will not show its UI

    # Construct and ensure the project directory exists
    project_folder = rf"{p1_path}"
    project_name = os.path.join(project_folder, f"{p2_path}")
    os.makedirs(project_folder, exist_ok=True)
    design_name = "TEAM 3 Bath Plate"

    # Launch Maxwell 3D in transient solution mode
    m3d = pyaedt.Maxwell3d(
        project=project_name,
        design=design_name,
        solution_type="Transient",
        version=AEDT_VERSION,
        non_graphical=NG_MODE,
        new_desktop=True,
    )
    # Set the model units to millimeters for consistency
    m3d.modeler.model_units = "mm"
    time.sleep(10)  # Wait for AEDT to fully initialize

    ################## Import or load CAD file ##################
    # Read the STEP file path from the DataFrame and import it into the modeler
    Import_modeler_object_value = df_Import_modeler['P1'].iloc[0]
    model_path = rf"{Import_modeler_object_value}"
    m3d.modeler.import_3d_cad(model_path)

    ################## Material assignment ##################
    # Access the materials manager
    materials = m3d.materials

    # Judgment 0: Directly assign existing materials to parts
    df_judgment_0 = df_material[df_material['Judgment'] == 0]
    rename_part_name_material_0 = (
        df_judgment_0.groupby('Rename')['Part_name']
        .apply(lambda x: list(dict.fromkeys(x)))
        .to_dict()
    )
    for Rename, Part_name in rename_part_name_material_0.items():
        m3d.assign_material(Part_name, material=f"{Rename}")

    # Judgment 1: Duplicate materials and set their properties based on P1–P6
    df_judgment_1 = df_material[df_material['Judgment'] == 1]
    rename_part_name_material_1 = df_judgment_1.groupby('Rename')['Part_name'].apply(list).to_dict()
    rename_name_material_1 = df_judgment_1.groupby('Rename')['Name'].apply(lambda x: ' '.join(set(x))).to_dict()
    for rename_type, names in rename_name_material_1.items():
        # Duplicate the base material under a new name
        materials.duplicate_material(material=f"{names}", name=f"{rename_type}")
        df_rename_1 = df_judgment_1[df_judgment_1['Rename'] == rename_type]
        for _, row in df_rename_1.iterrows():
            p1, p2, p3, p4, p5, p6 = row['P1'], row['P2'], row['P3'], row['P4'], row['P5'], row['P6']
            if pd.notna(p1) and pd.notna(p2):
                setattr(m3d.materials[f"{rename_type}"], f"{p1}", f"{p2}")
            if pd.notna(p3) and pd.notna(p4):
                setattr(m3d.materials[f"{rename_type}"], f"{p3}", f"{p4}")
            if pd.notna(p5) and pd.notna(p6):
                setattr(m3d.materials[f"{rename_type}"], f"{p5}", f"{p6}")
    for rename_type, part_names in rename_part_name_material_1.items():
        m3d.assign_material(assignment=part_names, material=f"{rename_type}")

    # Judgment 2: Additional material property adjustments (coordinate systems, coercivity)
    df_judgment_2 = df_material[df_material['Judgment'] == 2]
    rename_part_name_material_2 = df_judgment_2.groupby('Rename')['Part_name'].apply(list).to_dict()
    rename_name_material_2 = df_judgment_2.groupby('Rename')['Name'].apply(lambda x: ' '.join(set(x))).to_dict()
    for rename_type, names in rename_name_material_2.items():
        materials.duplicate_material(material=f"{names}", name=f"{rename_type}")
        df_rename_2 = df_judgment_2[df_judgment_2['Rename'] == rename_type]
        for _, row in df_rename_2.iterrows():
            p1, p2, p3, p4, p5, p6 = row['P1'], row['P2'], row['P3'], row['P4'], row['P5'], row['P6']
            if pd.notna(p1):
                m3d.materials[f"{rename_type}"].coordinate_system = f"{p1}"
            if pd.notna(p2) and pd.notna(p3):
                m3d.materials[f"{rename_type}"].set_magnetic_coercivity(value=p2, x=p3, y=0, z=0)
            if pd.notna(p4) and pd.notna(p5):
                setattr(m3d.materials[f"{rename_type}"], f"{p5}", f"{p6}")
    for rename_type, part_names in rename_part_name_material_2.items():
        m3d.assign_material(assignment=part_names, material=f"{rename_type}")

    ################## Excitation setup ##################
    # Gather coil, winding, and section data from DataFrames
    part_name_Cut_surface_Coil = df_Cut_surface_Coil['Part_name'].tolist()
    rename_Cut_surface_Coil = df_Cut_surface_Coil['Rename'].tolist()
    p2_Cut_surface_Coil = df_Cut_surface_Coil['P2'].tolist()
    p3_Cut_surface_Coil = df_Cut_surface_Coil['P3'].tolist()
    rename_Winding = df_Winding['Rename'].tolist()
    p1_Winding = df_Winding['P1'].tolist()
    p2_Winding = [bool(v) for v in df_Winding['P2'].tolist()]
    p3_Winding = df_Winding['P3'].tolist()

    # Create cutting surfaces and separate bodies
    p1_vals = df_Cut_surface_Coil['P1'].drop_duplicates().tolist()
    cut_values = ', '.join(p1_vals)
    m3d.modeler.section(part_name_Cut_surface_Coil, f"{cut_values}")
    new_sections = [obj + "_Section1" for obj in part_name_Cut_surface_Coil]
    m3d.modeler.separate_bodies(new_sections)
    # Remove unwanted faces after separation
    to_delete = [obj + "_Separate1" for obj in new_sections]
    m3d.modeler.delete(to_delete)

    # Assign coil and winding excitations to the separated bodies
    for sec, num, pol, coil_name, wtype, is_solid, curr, wname in zip(
            new_sections, p2_Cut_surface_Coil, p3_Cut_surface_Coil,
            rename_Cut_surface_Coil, p1_Winding, p2_Winding,
            p3_Winding, rename_Winding):
        m3d.assign_coil(sec, conductors_number=num, polarity=f"{pol}", name=f"{coil_name}")
        m3d.assign_winding(
            assignment=None, winding_type=f"{wtype}", is_solid=is_solid, current=curr,
            resistance=0, inductance=0, voltage=0,
            parallel_branches=1, phase=0, name=f"{wname}"
        )
        m3d.add_winding_coils(f"{wname}", coils=coil_name)

    ################## Mesh settings ##################
    # Group mesh assignments by object and apply mesh parameters
    mesh_groups = df_Mesh.groupby('Object')['Part_name'].apply(list).to_dict()
    mesh_params = df_Mesh.groupby('Object').first()[['P1', 'P2', 'P3']].to_dict('index')
    for obj_name, parts in mesh_groups.items():
        if obj_name in mesh_params:
            p1_val = bool(mesh_params[obj_name]['P1'])
            max_len = mesh_params[obj_name]['P2']
            max_elem = mesh_params[obj_name]['P3']
            m3d.mesh.assign_length_mesh(
                parts,
                inside_selection=p1_val,
                maximum_length=max_len,
                maximum_elements=max_elem
            )

    ################## Geometry creation ##################
    # Create polyhedral solids based on DataFrame parameters
    for _, row in df_create_modeler.iterrows():
        def safe_eval(val):
            return ast.literal_eval(val) if pd.notna(val) else []
        orientation = row['P1']
        center = safe_eval(row['P2'])
        origin = safe_eval(row['P3'])
        height = row['P4']
        num_sides = row['P6']
        name = row['Rename']
        material = row['P5']
        m3d.modeler.create_polyhedron(
            orientation=f"{orientation}",
            center=center,
            origin=origin,
            height=height,
            num_sides=num_sides,
            name=f"{name}",
            material=f"{material}"
        )

    ################## Region creation ##################
    # Create and assign a vacuum region around the model
    region_name = df_create_region['Rename'].values[0]
    pad_val = df_create_region['P1'].values[0]
    m3d.modeler.create_region(pad_value=pad_val, pad_type="Percentage Offset", name=f"{region_name}")
    m3d.assign_material(assignment=f"{region_name}", material="vacuum")

    ################## Motion setup ##################
    # Assign rotational motion to specified component
    part_name_motion = df_motion['Part_name'].values[0]
    coord_sys = df_motion['P1'].values[0]
    axis_dir = df_motion['P2'].values[0]
    pos_move = [bool(v) for v in df_motion['P3'].tolist()]
    start_pos = df_motion['P4'].values[0]
    has_limits = [bool(v) for v in df_motion['P5'].tolist()]
    ang_vel = df_motion['P6'].values[0]
    m3d.assign_rotate_motion(
        assignment=f"{part_name_motion}",
        coordinate_system=f"{coord_sys}",
        axis=f"{axis_dir}",
        positive_movement=pos_move,
        start_position=start_pos,
        has_rotation_limits=has_limits,
        negative_limit=0,
        angular_velocity=f"{ang_vel}"
    )

    ################## Solver setup ##################
    # Configure and run the transient simulation
    setup_name = df_setup['Rename'].values[0]
    stop_time = df_setup['P1'].values[0]
    time_step = df_setup['P2'].values[0]
    setup = m3d.create_setup(name=f"{setup_name}")
    setup.props["StopTime"] = f"{stop_time}"
    setup.props["TimeStep"] = f"{time_step}"
    setup.update()
    # Analyze using multiple cores and GPUs
    m3d.analyze_setup(cores=20, tasks=5, gpus=1)

    ################## Post-processing ##################
    # Extract torque vs. time data and save to CSV
    save_path = df_save['P1'].iloc[0]
    report = m3d.post.get_solution_data(
        expressions=["Moving1.Torque"],
        primary_sweep_variable="Time"
    )
    df_report = pd.DataFrame({
        'Time': report.primary_sweep_values,
        'Torque': report.data_magnitude()
    })
    df_report.to_csv(save_path, index=False)
    logging.info(f"Torque report saved: {save_path}")

    ################## Clean up ##################
    # Release the AEDT desktop session and clean temporary files
    m3d.release_desktop()
    time.sleep(5)
    project_name.cleanup()
