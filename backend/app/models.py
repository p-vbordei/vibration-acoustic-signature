"""Pydantic models for the v1 device data contract (defined by the firmware)."""
from typing import Literal

from pydantic import BaseModel, ConfigDict, Field

Status = Literal["OK", "WARN", "ALARM"]


class TopFeature(BaseModel):
    name: str
    z: float


class Features(BaseModel):
    rms: float
    nonharm: float
    h: list[float]


class Telemetry(BaseModel):
    model_config = ConfigDict(populate_by_name=True)
    schema_version: int = Field(alias="schema")
    device_id: str
    ts: int
    fw: str
    sample_rate: int
    fft_size: int
    axis: str
    status: Status
    score: float
    features: Features
    top: list[TopFeature] = []


class Spectrum(BaseModel):
    model_config = ConfigDict(populate_by_name=True)
    schema_version: int = Field(alias="schema")
    device_id: str
    bin_hz: float
    mag: list[float]
