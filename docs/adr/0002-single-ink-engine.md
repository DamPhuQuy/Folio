# One ink model for handwriting

The page stores the path and radius of each stroke. The same geometry drives
drawing, selection and erasing. Calligraphy varies the radius with direction
and pressure, bounded by the selected pen width. A pause lets the tip settle
at the last contact.

The importer converts supported strokes to this model. Older handwriting can
look different after conversion. Keep the original files for visual reference.
